#ifndef DESKTOPOS_GUI_DESKTOP_SHELL_H
#define DESKTOPOS_GUI_DESKTOP_SHELL_H

#include "controls/context_menu.h"
#include "start_menu.h"
#include "taskbar.h"
#include "taskbar_clock.h"
#include "window_renderer.h"

namespace desktopos::gui {
struct DesktopShellSceneState {
    bool initial_scene;
    bool redraw_windows;
    graphics_rect_t previous_windows[max_windows];
    int previous_window_count;
    graphics_rect_t previous_pointer;
    bool previous_pointer_valid;
    bool previous_start;
    graphics_rect_t previous_context;
    bool previous_context_open;
};

struct DesktopShellScene {
    DesktopShellSceneState *state;
    const app_registry_t *apps;
    WindowManager *window_manager;
    const graphics_texture_t *icons;
    size_t icon_capacity;
    const graphics_texture_t *taskbar_texture;
    const graphics_texture_t *cursor;
    StartMenu *start_menu;
    ContextMenu *context_menu;
    TaskbarClock *clock;
    int pointer_x;
    int pointer_y;
    int taskbar_height;
    bool classic_theme;
    void *render_context;
    void (*restore_background)(void *context, graphics_surface_t *canvas, graphics_rect_t bounds);
    void (*draw_window)(void *context, Window &window, int index);
    void (*draw_taskbar_backdrop)(void *context, graphics_surface_t *canvas, int width, int y);
};

bool desktop_shell_render(DesktopShellScene *scene, bool clock_refresh);
} // namespace desktopos::gui

#endif
