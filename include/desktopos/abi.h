#ifndef DESKTOPOS_ABI_H
#define DESKTOPOS_ABI_H

#include <stdint.h>

/* Stable values shared by the freestanding kernel and user ELFs. */
enum {
    DESKTOPOS_SYS_EXIT = 0,
    DESKTOPOS_SYS_WRITE = 1,
    DESKTOPOS_SYS_GETPID = 2,
    DESKTOPOS_SYS_YIELD = 3,
    DESKTOPOS_SYS_VFS_READ = 4,
    DESKTOPOS_SYS_GUI_SUBMIT = 5,
    DESKTOPOS_SYS_EVENT_POLL = 6,
    DESKTOPOS_SYS_MAX_VFS_READ = 256,
    DESKTOPOS_SYS_MAX_PATH = 128,
    DESKTOPOS_SYS_MAX_WRITE = 256,
    DESKTOPOS_GUI_MAX_COMMANDS = 16,
    DESKTOPOS_GUI_TEXT_BYTES = 48,
    DESKTOPOS_EVENT_QUEUE_CAPACITY = 64,
    DESKTOPOS_SYS_MAX_EVENTS = 16
};

enum { DESKTOPOS_GUI_FILL_RECT = 1, DESKTOPOS_GUI_DRAW_TEXT = 2 };
enum { DESKTOPOS_EVENT_KEYBOARD = 1, DESKTOPOS_EVENT_MOUSE = 2, DESKTOPOS_EVENT_WINDOW_CLOSED = 3 };

enum {
    DESKTOPOS_ENOENT = 2,
    DESKTOPOS_EACCES = 13,
    DESKTOPOS_EFAULT = 14,
    DESKTOPOS_EINVAL = 22,
    DESKTOPOS_ENOSYS = 38
};

typedef struct {
    int64_t value;
    uint64_t error;
} desktopos_syscall_result_t;

typedef struct {
    uint32_t type;
    int32_t x, y, width, height;
    uint32_t color;
    char text[DESKTOPOS_GUI_TEXT_BYTES];
} desktopos_gui_command_t;

/* Fixed-width, loss-detectable input records shared by kernel and user ELFs. */
typedef struct {
    uint32_t type;
    int32_t a, b;
    uint32_t c, d;
} desktopos_event_t;

#endif
