#include "../fs/vfs.h"
#include <kernel/apps.h>
#include <kernel/log.h>
#include <kernel/process.h>
#include <kernel/string.h>

#define PAGE_SIZE 4096ULL
#define USER_LIMIT (1ULL << 47)
#define USER_STACK_TOP 0x00007ffffff000ULL
#define USER_STACK_PAGES 16
#define ELF_PT_LOAD 1u
#define ELF_PF_X 1u
#define ELF_PF_W 2u

struct elf64_header {
    uint8_t ident[16];
    uint16_t type, machine;
    uint32_t version;
    uint64_t entry, phoff, shoff;
    uint32_t flags;
    uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
} PACKED;
struct elf64_program_header {
    uint32_t type, flags;
    uint64_t offset, vaddr, paddr, filesz, memsz, align;
} PACKED;

static process_t processes[PROCESS_MAX];
static uint64_t next_pid;
static size_t allocated_count;

static bool add_overflow(uint64_t a, uint64_t b, uint64_t *result) {
    *result = a + b;
    return *result < a;
}

static bool process_map_page(process_t *process, uint64_t address, bool writable) {
    if (process->page_count == PROCESS_MAX_PAGES)
        return false;
    uint64_t physical = pmm_alloc_page();
    if (!physical)
        return false;
    memset(vmm_phys_to_virt(physical), 0, PAGE_SIZE);
    if (!vmm_space_map(&process->address_space, address, physical, 5 | (writable ? 2 : 0))) {
        pmm_free_page(physical);
        return false;
    }
    process->pages[process->page_count++] = physical;
    return true;
}

static bool copy_to_user_impl(process_t *process, uint64_t destination, const void *source,
                              size_t size, bool require_write) {
    const uint8_t *input = source;
    uint64_t end;
    if (add_overflow(destination, size, &end) || end > USER_LIMIT)
        return false;
    while (size) {
        uint64_t physical, flags;
        if (!vmm_space_translate(&process->address_space, destination, &physical, &flags) ||
            !(flags & 4) || (require_write && !(flags & 2)))
            return false;
        size_t chunk = PAGE_SIZE - (destination & (PAGE_SIZE - 1));
        if (chunk > size)
            chunk = size;
        memcpy(vmm_phys_to_virt(physical), input, chunk);
        destination += chunk;
        input += chunk;
        size -= chunk;
    }
    return true;
}

bool process_copy_to_user(process_t *process, uint64_t destination, const void *source,
                          size_t size) {
    return copy_to_user_impl(process, destination, source, size, true);
}

bool process_user_write_range_valid(const process_t *process, uint64_t destination, size_t size) {
    if (!process || !process->allocated)
        return false;
    uint64_t end;
    if (add_overflow(destination, size, &end) || end > USER_LIMIT)
        return false;
    while (size) {
        uint64_t physical, flags;
        if (!vmm_space_translate(&process->address_space, destination, &physical, &flags) ||
            !(flags & 4) || !(flags & 2))
            return false;
        size_t chunk = PAGE_SIZE - (destination & (PAGE_SIZE - 1));
        if (chunk > size)
            chunk = size;
        destination += chunk;
        size -= chunk;
    }
    return true;
}

void process_init(void) {
    memset(processes, 0, sizeof(processes));
    next_pid = 1;
    allocated_count = 0;
}

process_t *process_create(void) {
    if (allocated_count == PROCESS_MAX)
        return 0;
    process_t *slot = 0;
    for (size_t i = 0; i < PROCESS_MAX; i++)
        if (!processes[i].allocated) {
            slot = &processes[i];
            break;
        }
    if (!slot)
        return 0;
    vmm_space_t space = {0};
    if (!vmm_space_create(&space))
        return 0;
    uint64_t pid = next_pid++;
    if (!pid)
        pid = next_pid++;
    *slot =
        (process_t){.pid = pid, .address_space = space, .app_slot = UINT8_MAX, .allocated = true};
    allocated_count++;
    return slot;
}

bool process_destroy(process_t *process) {
    uintptr_t address = (uintptr_t)process;
    uintptr_t begin = (uintptr_t)&processes[0];
    uintptr_t end = (uintptr_t)&processes[PROCESS_MAX];
    if (!process || address < begin || address >= end || (address - begin) % sizeof(processes[0]) ||
        !process->allocated)
        return false;
    if (vmm_space_is_active(&process->address_space))
        return false;
    for (size_t i = 0; i < process->page_count; i++)
        pmm_free_page(process->pages[i]);
    vmm_space_destroy(&process->address_space);
    if (process->address_space.root_physical)
        return false;
    memset(process, 0, sizeof(*process));
    allocated_count--;
    return true;
}

bool process_load_elf(const struct vfs_node *image, process_t **result) {
    if (result)
        *result = 0;
    if (!image || image->type != VFS_FILE || !image->data || !result ||
        image->size < sizeof(struct elf64_header))
        return false;
    const uint8_t *bytes = image->data;
    const struct elf64_header *header = image->data;
    if (memcmp(header->ident,
               "\x7f"
               "ELF",
               4) ||
        header->ident[4] != 2 || header->ident[5] != 1 || header->ident[6] != 1 ||
        header->type != 2 || header->machine != 62 || header->version != 1 ||
        header->ehsize != sizeof(*header) ||
        header->phentsize != sizeof(struct elf64_program_header) || !header->phnum ||
        header->phnum > 64)
        return false;
    uint64_t phbytes = (uint64_t)header->phnum * header->phentsize, phend;
    if (add_overflow(header->phoff, phbytes, &phend) || phend > image->size)
        return false;

    process_t *process = process_create();
    if (!process)
        return false;
    bool entry_executable = false;
    for (uint16_t i = 0; i < header->phnum; i++) {
        const struct elf64_program_header *ph =
            (const struct elf64_program_header *)(bytes + header->phoff +
                                                  (uint64_t)i * header->phentsize);
        if (ph->type != ELF_PT_LOAD || !ph->memsz)
            continue;
        uint64_t vend, fend;
        if (ph->filesz > ph->memsz || add_overflow(ph->vaddr, ph->memsz, &vend) ||
            add_overflow(ph->offset, ph->filesz, &fend) || fend > image->size ||
            ph->vaddr < PAGE_SIZE || vend > USER_LIMIT ||
            (ph->align > 1 && ((ph->align & (ph->align - 1)) ||
                               (ph->vaddr & (ph->align - 1)) != (ph->offset & (ph->align - 1)))))
            goto fail;
        uint64_t first_page = ph->vaddr & ~(PAGE_SIZE - 1);
        uint64_t page_end;
        if (add_overflow(vend, PAGE_SIZE - 1, &page_end))
            goto fail;
        page_end &= ~(PAGE_SIZE - 1);
        for (uint64_t page = first_page; page < page_end; page += PAGE_SIZE) {
            uint64_t existing;
            if (vmm_space_translate(&process->address_space, page, &existing, 0) ||
                !process_map_page(process, page, (ph->flags & ELF_PF_W) != 0))
                goto fail;
        }
        if (ph->filesz &&
            !copy_to_user_impl(process, ph->vaddr, bytes + ph->offset, (size_t)ph->filesz, false))
            goto fail;
        if ((ph->flags & ELF_PF_X) && header->entry >= ph->vaddr && header->entry < vend)
            entry_executable = true;
    }
    if (!entry_executable)
        goto fail;
    process->entry = header->entry;
    process->user_stack = USER_STACK_TOP;
    for (unsigned i = 0; i < USER_STACK_PAGES; i++) {
        uint64_t page = USER_STACK_TOP - (uint64_t)(i + 1) * PAGE_SIZE;
        uint64_t existing;
        if (vmm_space_translate(&process->address_space, page, &existing, 0) ||
            !process_map_page(process, page, true))
            goto fail;
    }
    *result = process;
    return true;
fail:
    (void)process_destroy(process);
    return false;
}

bool process_copy_from_user(const process_t *process, void *destination, uint64_t source,
                            size_t size) {
    uint8_t *output = destination;
    uint64_t end;
    if (!process || !process->allocated || (!destination && size) ||
        add_overflow(source, size, &end) || end > USER_LIMIT)
        return false;
    while (size) {
        uint64_t physical, flags;
        if (!vmm_space_translate(&process->address_space, source, &physical, &flags) ||
            !(flags & 4))
            return false;
        size_t chunk = PAGE_SIZE - (source & (PAGE_SIZE - 1));
        if (chunk > size)
            chunk = size;
        memcpy(output, vmm_phys_to_virt(physical), chunk);
        source += chunk;
        output += chunk;
        size -= chunk;
    }
    return true;
}

process_t *process_find(uint64_t pid) {
    if (!pid)
        return 0;
    for (size_t i = 0; i < PROCESS_MAX; i++)
        if (processes[i].allocated && processes[i].pid == pid)
            return &processes[i];
    return 0;
}

size_t process_count(void) { return allocated_count; }

bool process_app_running(uint8_t app_slot) {
    if (app_slot >= APP_MANIFEST_MAX_APPS)
        return false;
    for (size_t i = 0; i < PROCESS_MAX; i++)
        if (processes[i].allocated && processes[i].app_slot == app_slot)
            return true;
    return false;
}

bool process_gui_frame_pending(void) {
    for (size_t i = 0; i < PROCESS_MAX; i++)
        if (processes[i].allocated && processes[i].gui_dirty)
            return true;
    return false;
}

bool process_gui_submit(process_t *process, const desktopos_gui_command_t *commands, size_t count) {
    if (!process || !process->allocated || !(process->capabilities & APP_CAP_GUI))
        return false;
    if (count > DESKTOPOS_GUI_MAX_COMMANDS || (count && !commands) || process->app_slot >= 16)
        return false;
    for (size_t i = 0; i < count; i++) {
        const desktopos_gui_command_t *command = &commands[i];
        if (command->x < -4096 || command->x > 4096 || command->y < -4096 || command->y > 4096 ||
            command->width < 0 || command->width > 4096 || command->height < 0 ||
            command->height > 4096)
            return false;
        if (command->type == DESKTOPOS_GUI_FILL_RECT) {
            if (!command->width || !command->height)
                return false;
        } else if (command->type == DESKTOPOS_GUI_DRAW_TEXT) {
            bool terminated = false;
            for (size_t j = 0; j < sizeof(command->text); j++)
                if (!command->text[j]) {
                    terminated = true;
                    break;
                }
            if (!terminated)
                return false;
        } else {
            return false;
        }
    }
    if (count)
        memcpy(process->gui_commands, commands, count * sizeof(*commands));
    process->gui_command_count = (uint8_t)count;
    process->gui_dirty = true;
    klogf(LOG_DEBUG, "GUI frame submitted app=%u pid=%u commands=%u", process->app_slot,
          (unsigned)process->pid, (unsigned)process->gui_command_count);
    return true;
}

size_t process_gui_frame_copy(uint8_t app_slot, desktopos_gui_command_t *commands,
                              size_t capacity) {
    if (app_slot >= 16 || (!commands && capacity))
        return 0;
    const process_t *selected = 0;
    for (size_t i = 0; i < PROCESS_MAX; i++) {
        if (processes[i].allocated && processes[i].app_slot == app_slot &&
            (!selected || processes[i].pid > selected->pid))
            selected = &processes[i];
    }
    if (!selected || !selected->gui_command_count)
        return 0;
    size_t count = selected->gui_command_count;
    if (count > capacity)
        count = capacity;
    if (count)
        memcpy(commands, selected->gui_commands, count * sizeof(*commands));
    ((process_t *)selected)->gui_dirty = false;
    klogf(LOG_DEBUG, "GUI frame copied app=%u pid=%u commands=%u", (unsigned)app_slot,
          (unsigned)selected->pid, (unsigned)count);
    return count;
}

bool process_event_push(uint8_t app_slot, const desktopos_event_t *event) {
    if (app_slot >= APP_MANIFEST_MAX_APPS || !event)
        return false;
    process_t *selected = 0;
    for (size_t i = 0; i < PROCESS_MAX; i++) {
        process_t *candidate = &processes[i];
        if (candidate->allocated && candidate->app_slot == app_slot &&
            (candidate->capabilities & APP_CAP_EVENTS) &&
            (!selected || candidate->pid > selected->pid))
            selected = candidate;
    }
    if (!selected || selected->event_count == DESKTOPOS_EVENT_QUEUE_CAPACITY)
        return false;
    selected->events[selected->event_head] = *event;
    selected->event_head = (uint8_t)((selected->event_head + 1) % DESKTOPOS_EVENT_QUEUE_CAPACITY);
    selected->event_count++;
    return true;
}

size_t process_event_read(process_t *process, desktopos_event_t *events, size_t capacity) {
    if (!process || !process->allocated || (!events && capacity))
        return 0;
    size_t count = process->event_count;
    if (count > capacity)
        count = capacity;
    for (size_t i = 0; i < count; i++) {
        events[i] = process->events[process->event_tail];
        process->event_tail = (uint8_t)((process->event_tail + 1) % DESKTOPOS_EVENT_QUEUE_CAPACITY);
        process->event_count--;
    }
    return count;
}
