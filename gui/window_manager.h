#ifndef DESKTOPOS_GUI_WINDOW_MANAGER_H
#define DESKTOPOS_GUI_WINDOW_MANAGER_H

#include <stdint.h>

namespace desktopos::gui {
constexpr int max_windows = 16;

struct Window {
    uint8_t app;
    int x, y, w, h;
    int restore_x, restore_y, restore_w, restore_h;
    bool visible, minimized, maximized;
};

struct WindowManager {
    Window windows[max_windows];
    int order[max_windows];
    int count;
    int focused;
};

void window_manager_init(WindowManager *manager);
int window_manager_find(const WindowManager *manager, uint8_t app);
int window_manager_open(WindowManager *manager, uint8_t app, const char *app_id, int screen_width,
                        int screen_height, int taskbar_height);
bool window_manager_focus(WindowManager *manager, int index);
bool window_manager_close(WindowManager *manager, int index);
bool window_manager_toggle_maximize(WindowManager *manager, int index, int screen_width,
                                    int screen_height, int taskbar_height);
} // namespace desktopos::gui

#endif
