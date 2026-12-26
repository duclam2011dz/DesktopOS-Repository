#include <desktopos/syscall.h>
#include <generated/version.h>

int app_main(void) {
    static const desktopos_gui_command_t frame[] = {
        {.type = DESKTOPOS_GUI_DRAW_TEXT,
         .x = 10,
         .y = 18,
         .color = 0x14263d,
         .text = "DesktopOS " DESKTOPOS_VERSION},
        {.type = DESKTOPOS_GUI_DRAW_TEXT,
         .x = 10,
         .y = 48,
         .color = 0x14263d,
         .text = "A small x86_64 Limine-based desktop OS."},
        {.type = DESKTOPOS_GUI_DRAW_TEXT,
         .x = 10,
         .y = 78,
         .color = 0x14263d,
         .text = "Built with AssetForge generated artwork."},
    };
    desktopos_syscall_result_t submitted = desktopos_gui_submit(frame, 3);
    if (submitted.error || submitted.value != 3)
        return 1;
    static const char ready[] = "USERSPACE_ABOUT_FRAME_READY";
    if (desktopos_write(ready, sizeof(ready) - 1).error)
        return 2;

    desktopos_event_t events[DESKTOPOS_SYS_MAX_EVENTS];
    for (;;) {
        desktopos_syscall_result_t result = desktopos_event_poll(events, DESKTOPOS_SYS_MAX_EVENTS);
        if (result.error)
            return 3;
        for (int64_t i = 0; i < result.value; i++)
            if (events[i].type == DESKTOPOS_EVENT_WINDOW_CLOSED)
                return 0;
        (void)desktopos_yield();
    }
}
