#ifndef DESKTOPOS_GUI_TASKBAR_H
#define DESKTOPOS_GUI_TASKBAR_H

#include "window_manager.h"
extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
enum class TaskbarActionKind { none, open_start, activate_window };
struct TaskbarAction {
    TaskbarActionKind kind;
    int index;
};
struct TaskbarClickHandlers {
    void *context;
    void (*open_start)(void *context);
    void (*activate_window)(void *context, int window_slot);
};

void taskbar_draw_base(graphics_surface_t *canvas, const graphics_texture_t *texture, int width,
                       int height, int taskbar_height, bool classic_theme);
void taskbar_draw_windows(graphics_surface_t *canvas, const WindowManager *manager,
                          const graphics_texture_t *icons, size_t icon_capacity, int taskbar_y);
TaskbarAction taskbar_hit_test(int x, int y, int screen_height, int taskbar_height,
                               int window_count);
bool taskbar_dispatch_click(int x, int y, int screen_height, int taskbar_height,
                            const WindowManager *manager, const TaskbarClickHandlers *handlers);
} // namespace desktopos::gui

#endif
