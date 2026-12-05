#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>
#include <limine.h>

#define PAGE_SIZE 4096ULL
#define MAX_FRAMES (1ULL << 24)
#define BITMAP_BYTES ((MAX_FRAMES + 7) / 8)

static uint8_t used[BITMAP_BYTES] ALIGNED(4096);
static uint8_t managed[BITMAP_BYTES] ALIGNED(4096);
static uint64_t frames, free_count, scan;
extern volatile struct limine_memmap_request memmap_request;
extern volatile struct limine_module_request initramfs_request;
extern uint64_t hhdm_offset;

static bool get_bit(const uint8_t *map, uint64_t n) { return (map[n >> 3] >> (n & 7)) & 1; }
static void set_bit(uint8_t *map, uint64_t n, bool value) {
    uint8_t mask = (uint8_t)(1u << (n & 7));
    if (value)
        map[n >> 3] |= mask;
    else
        map[n >> 3] &= (uint8_t)~mask;
}

static uint64_t range_end(uint64_t base, uint64_t length) {
    return length > UINT64_MAX - base ? UINT64_MAX : base + length;
}

static void mark_usable(uint64_t base, uint64_t length) {
    uint64_t end = range_end(base, length);
    uint64_t first = base / PAGE_SIZE + ((base % PAGE_SIZE) != 0);
    uint64_t last = end / PAGE_SIZE;
    if (last > MAX_FRAMES)
        last = MAX_FRAMES;
    if (first > last)
        return;
    if (last > frames)
        frames = last;
    for (uint64_t page = first; page < last; page++) {
        set_bit(managed, page, true);
        set_bit(used, page, false);
    }
}

void pmm_reserve_range(uint64_t physical, uint64_t length) {
    if (!length || physical >= MAX_FRAMES * PAGE_SIZE)
        return;
    uint64_t end = range_end(physical, length);
    if (end > MAX_FRAMES * PAGE_SIZE)
        end = MAX_FRAMES * PAGE_SIZE;
    uint64_t first = physical / PAGE_SIZE;
    uint64_t last = end / PAGE_SIZE + ((end % PAGE_SIZE) != 0);
    if (last > frames)
        last = frames;
    for (uint64_t page = first; page < last; page++) {
        if (get_bit(managed, page) && !get_bit(used, page) && free_count)
            free_count--;
        set_bit(managed, page, false);
        set_bit(used, page, true);
    }
}

void pmm_init_ranges(const pmm_range_t *ranges, size_t count) {
    memset(used, 0xff, sizeof(used));
    memset(managed, 0, sizeof(managed));
    frames = free_count = scan = 0;
    if (ranges) {
        for (size_t i = 0; i < count; i++)
            if (ranges[i].usable)
                mark_usable(ranges[i].base, ranges[i].length);
        for (size_t i = 0; i < count; i++)
            if (!ranges[i].usable)
                pmm_reserve_range(ranges[i].base, ranges[i].length);
    }
    for (uint64_t page = 0; page < frames; page++)
        if (get_bit(managed, page) && !get_bit(used, page))
            free_count++;
    if (frames && get_bit(managed, 0) && !get_bit(used, 0)) {
        set_bit(used, 0, true);
        set_bit(managed, 0, false);
        free_count--;
    }
}

void pmm_init(void) {
    struct limine_memmap_response *response = memmap_request.response;
    if (!response || !response->entries || !response->entry_count) {
        log_write(LOG_ERROR, "PMM: unavailable memory map; allocator remains empty");
        pmm_init_ranges(0, 0);
        return;
    }
    if (response->entry_count > 512) {
        log_write(LOG_ERROR, "PMM: too many memory map entries");
        pmm_init_ranges(0, 0);
        return;
    }
    pmm_range_t ranges[512];
    for (uint64_t i = 0; i < response->entry_count; i++) {
        const struct limine_memmap_entry *entry = response->entries[i];
        ranges[i] = (pmm_range_t){entry->base, entry->length, entry->type == LIMINE_MEMMAP_USABLE};
    }
    pmm_init_ranges(ranges, response->entry_count);

    struct limine_module_response *modules = initramfs_request.response;
    if (modules && modules->modules) {
        for (uint64_t i = 0; i < modules->module_count; i++) {
            struct limine_file *file = modules->modules[i];
            if (file && file->address && file->size) {
                uint64_t address = (uint64_t)(uintptr_t)file->address;
                uint64_t physical = address >= hhdm_offset ? address - hhdm_offset : address;
                pmm_reserve_range(physical, file->size);
            }
        }
    }
    klogf(LOG_INFO, "PMM: %u MiB managed, %u pages free", (unsigned)((frames * PAGE_SIZE) >> 20),
          (unsigned)free_count);
}

uint64_t pmm_alloc_page(void) {
    if (!free_count || !frames)
        return 0;
    for (uint64_t n = 0; n < frames; n++) {
        uint64_t page = (scan + n) % frames;
        if (get_bit(managed, page) && !get_bit(used, page)) {
            set_bit(used, page, true);
            free_count--;
            scan = (page + 1) % frames;
            return page * PAGE_SIZE;
        }
    }
    return 0;
}

void pmm_free_page(uint64_t physical) {
    if ((physical & (PAGE_SIZE - 1)) || !frames)
        return;
    uint64_t page = physical / PAGE_SIZE;
    if (page >= frames || !get_bit(managed, page) || !get_bit(used, page))
        return;
    set_bit(used, page, false);
    free_count++;
    if (page < scan)
        scan = page;
}

uint64_t pmm_total_pages(void) { return frames; }
uint64_t pmm_free_pages(void) { return free_count; }
