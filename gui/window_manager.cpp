#include "window_manager.h"

namespace desktopos::gui {
static bool same_id(const char *left, const char *right) {
    if (!left || !right)
        return false;
    while (*left && *left == *right) {
        left++;
        right++;
    }
    return *left == *right;
}

void window_manager_init(WindowManager *manager) {
    if (!manager)
        return;
    *manager = {};
    manager->focused = -1;
}

int window_manager_find(const WindowManager *manager, uint8_t app) {
    if (!manager)
        return -1;
    for (int i = 0; i < max_windows; i++)
        if (manager->windows[i].visible && manager->windows[i].app == app)
            return i;
    return -1;
}

bool window_manager_focus(WindowManager *manager, int index) {
    if (!manager || index < 0 || index >= max_windows || !manager->windows[index].visible)
        return false;
    manager->windows[index].minimized = false;
    manager->focused = index;
    for (int i = 0; i < manager->count; i++) {
        if (manager->order[i] == index) {
            for (int j = i; j + 1 < manager->count; j++)
                manager->order[j] = manager->order[j + 1];
            manager->count--;
            break;
        }
    }
    if (manager->count >= max_windows)
        return false;
    manager->order[manager->count++] = index;
    return true;
}

int window_manager_open(WindowManager *manager, uint8_t app, const char *app_id, int screen_width,
                        int screen_height, int taskbar_height) {
    if (!manager || !app_id || screen_width <= 24 || screen_height <= taskbar_height + 24)
        return -1;
    int existing = window_manager_find(manager, app);
    if (existing >= 0)
        return window_manager_focus(manager, existing) ? existing : -1;
    int slot = -1;
    for (int i = 0; i < max_windows; i++) {
        if (!manager->windows[i].visible) {
            slot = i;
            break;
        }
    }
    if (slot < 0 || manager->count >= max_windows)
        return -1;
    int width = same_id(app_id, "terminal") ? 560 : same_id(app_id, "explorer") ? 540 : 440;
    int height = same_id(app_id, "terminal") ? 360 : same_id(app_id, "explorer") ? 390 : 300;
    if (width > screen_width - 24)
        width = screen_width - 24;
    if (height > screen_height - taskbar_height - 24)
        height = screen_height - taskbar_height - 24;
    manager->windows[slot] = {
        app,
        (screen_width - width) / 2 + (manager->count % 5) * 18,
        (screen_height - taskbar_height - height) / 2 + (manager->count % 5) * 16,
        width,
        height,
        0,
        0,
        0,
        0,
        true,
        false,
        false,
    };
    return window_manager_focus(manager, slot) ? slot : -1;
}

bool window_manager_close(WindowManager *manager, int index) {
    if (!manager || index < 0 || index >= max_windows || !manager->windows[index].visible)
        return false;
    manager->windows[index].visible = false;
    manager->windows[index].minimized = false;
    for (int i = 0; i < manager->count; i++) {
        if (manager->order[i] == index) {
            for (int j = i; j + 1 < manager->count; j++)
                manager->order[j] = manager->order[j + 1];
            manager->count--;
            break;
        }
    }
    manager->focused = manager->count ? manager->order[manager->count - 1] : -1;
    return true;
}

bool window_manager_toggle_maximize(WindowManager *manager, int index, int screen_width,
                                    int screen_height, int taskbar_height) {
    if (!manager || index < 0 || index >= max_windows || !manager->windows[index].visible)
        return false;
    Window &window = manager->windows[index];
    if (!window.maximized) {
        window.restore_x = window.x;
        window.restore_y = window.y;
        window.restore_w = window.w;
        window.restore_h = window.h;
        window.x = 0;
        window.y = 0;
        window.w = screen_width;
        window.h = screen_height - taskbar_height;
        window.maximized = true;
    } else {
        window.x = window.restore_x;
        window.y = window.restore_y;
        window.w = window.restore_w;
        window.h = window.restore_h;
        window.maximized = false;
    }
    return window_manager_focus(manager, index);
}
} // namespace desktopos::gui
