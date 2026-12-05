#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>
#include <limine.h>
#define PAGE_SIZE 4096ULL
#define MAX_FRAMES (1ULL << 24)
static uint8_t bitmap[(MAX_FRAMES + 7) / 8] ALIGNED(4096);
static uint64_t frames, free_count, scan;
extern volatile struct limine_memmap_request memmap_request;
static bool bit(uint64_t n) { return (bitmap[n >> 3] >> (n & 7)) & 1; }
static void set(uint64_t n, bool used) {
    uint8_t m = 1u << (n & 7);
    if (used)
        bitmap[n >> 3] |= m;
    else
        bitmap[n >> 3] &= ~m;
}
void pmm_init(void) {
    memset(bitmap, 0xff, sizeof(bitmap));
    uint64_t highest = 0;
    struct limine_memmap_response *r = memmap_request.response;
    for (uint64_t i = 0; i < r->entry_count; i++) {
        struct limine_memmap_entry *e = r->entries[i];
        uint64_t end = (e->base + e->length) / PAGE_SIZE;
        if (end > highest)
            highest = end;
        if (e->type == LIMINE_MEMMAP_USABLE) {
            uint64_t a = (e->base + PAGE_SIZE - 1) / PAGE_SIZE,
                     b = (e->base + e->length) / PAGE_SIZE;
            if (b > MAX_FRAMES)
                b = MAX_FRAMES;
            for (uint64_t n = a; n < b; n++)
                set(n, false);
        }
    }
    frames = highest < MAX_FRAMES ? highest : MAX_FRAMES;
    for (uint64_t n = 0; n < frames; n++)
        if (!bit(n))
            free_count++;
    if (frames && !bit(0)) {
        set(0, true);
        free_count--;
    }
    klogf(LOG_INFO, "PMM: %u MiB managed, %u pages free", (unsigned)((frames * PAGE_SIZE) >> 20),
          (unsigned)free_count);
}
uint64_t pmm_alloc_page(void) {
    if (!free_count)
        return 0;
    for (uint64_t n = 0; n < frames; n++) {
        uint64_t i = (scan + n) % frames;
        if (!bit(i)) {
            set(i, true);
            free_count--;
            scan = (i + 1) % frames;
            return i * PAGE_SIZE;
        }
    }
    return 0;
}
void pmm_free_page(uint64_t p) {
    uint64_t i = p / PAGE_SIZE;
    if ((p & (PAGE_SIZE - 1)) || i >= frames || !bit(i))
        return;
    set(i, false);
    free_count++;
}
uint64_t pmm_total_pages(void) { return frames; }
uint64_t pmm_free_pages(void) { return free_count; }
