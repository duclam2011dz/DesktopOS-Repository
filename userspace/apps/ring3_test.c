#include <desktopos/syscall.h>

int app_main(void) {
    static const char ready[] = "USERSPACE_RING3_SYSCALL_OK";
    desktopos_syscall_result_t id = desktopos_getpid();
    if (id.error || id.value <= 0)
        return 10;
    desktopos_syscall_result_t write_result = desktopos_write(ready, sizeof(ready) - 1);
    if (write_result.error || write_result.value != (int64_t)(sizeof(ready) - 1))
        return 11;
    desktopos_syscall_result_t yield_result = desktopos_yield();
    if (yield_result.error)
        return 12;
    static const char manifest_path[] = "/usr/share/desktopos/apps/manifest.json";
    char manifest_header[96];
    desktopos_syscall_result_t read_result =
        desktopos_vfs_read(manifest_path, 0, manifest_header, sizeof(manifest_header));
    if (read_result.error == DESKTOPOS_EACCES) {
        static const char denied[] = "USERSPACE_VFS_DENIED_OK";
        if (desktopos_write(denied, sizeof(denied) - 1).error)
            return 13;
        return 0;
    }
    if (read_result.error || read_result.value != sizeof(manifest_header) ||
        manifest_header[0] != '{')
        return 13;
    static const char vfs_ready[] = "USERSPACE_VFS_READ_OK";
    if (desktopos_write(vfs_ready, sizeof(vfs_ready) - 1).error)
        return 14;
    static const desktopos_gui_command_t frame[] = {{.type = DESKTOPOS_GUI_DRAW_TEXT,
                                                     .x = 12,
                                                     .y = 12,
                                                     .color = 0xffffff,
                                                     .text = "Ring-3 GUI frame"}};
    desktopos_syscall_result_t gui_result = desktopos_gui_submit(frame, 1);
    if (gui_result.error || gui_result.value != 1)
        return 15;
    static const char gui_ready[] = "USERSPACE_GUI_FRAME_OK";
    if (desktopos_write(gui_ready, sizeof(gui_ready) - 1).error)
        return 16;
    if (id.value == 1) {
        desktopos_event_t events[DESKTOPOS_SYS_MAX_EVENTS];
        for (unsigned attempt = 0; attempt < 3000; attempt++) {
            desktopos_syscall_result_t event_result =
                desktopos_event_poll(events, DESKTOPOS_SYS_MAX_EVENTS);
            if (event_result.error)
                return 17;
            for (int64_t i = 0; i < event_result.value; i++) {
                if (events[i].type == DESKTOPOS_EVENT_KEYBOARD && events[i].a == 1 &&
                    events[i].b == 'a') {
                    static const char event_ready[] = "USERSPACE_EVENT_READ_OK";
                    if (desktopos_write(event_ready, sizeof(event_ready) - 1).error)
                        return 18;
                    return 0;
                }
            }
            (void)desktopos_yield();
        }
        return 19;
    }
    return 0;
}
