#ifndef DESKTOPOS_PROCESS_H
#define DESKTOPOS_PROCESS_H
#include <desktopos/abi.h>
#include <kernel/memory.h>

enum { PROCESS_MAX = 8, PROCESS_MAX_PAGES = 4096 };
struct vfs_node;
typedef struct {
    uint64_t pid;
    uint32_t capabilities;
    vmm_space_t address_space;
    uint64_t entry, user_stack;
    uint8_t app_slot;
    uint8_t gui_command_count;
    bool gui_dirty;
    uint8_t event_head, event_tail, event_count;
    desktopos_gui_command_t gui_commands[DESKTOPOS_GUI_MAX_COMMANDS];
    desktopos_event_t events[DESKTOPOS_EVENT_QUEUE_CAPACITY];
    uint64_t pages[PROCESS_MAX_PAGES];
    size_t page_count;
    bool allocated;
} process_t;

void process_init(void);
process_t *process_create(void);
bool process_load_elf(const struct vfs_node *image, process_t **result);
bool process_destroy(process_t *process);
process_t *process_find(uint64_t pid);
size_t process_count(void);
bool process_app_running(uint8_t app_slot);
bool process_gui_frame_pending(void);
bool process_gui_submit(process_t *process, const desktopos_gui_command_t *commands, size_t count);
size_t process_gui_frame_copy(uint8_t app_slot, desktopos_gui_command_t *commands, size_t capacity);
bool process_event_push(uint8_t app_slot, const desktopos_event_t *event);
size_t process_event_read(process_t *process, desktopos_event_t *events, size_t capacity);
bool process_user_write_range_valid(const process_t *process, uint64_t destination, size_t size);
bool process_copy_from_user(const process_t *process, void *destination, uint64_t source,
                            size_t size);
bool process_copy_to_user(process_t *process, uint64_t destination, const void *source,
                          size_t size);

#endif
