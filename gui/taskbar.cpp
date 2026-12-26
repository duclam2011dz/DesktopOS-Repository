#include "taskbar.h"
extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
namespace {
constexpr uint32_t ink = 0x14263d;
constexpr uint32_t white = 0xf7fbff;
constexpr uint32_t glass = 0xb8d5ed;
} // namespace

void taskbar_draw_base(graphics_surface_t *canvas, const graphics_texture_t *texture, int width,
                       int height, int taskbar_height, bool classic_theme) {
    if (!canvas || width <= 0 || height < taskbar_height || taskbar_height <= 0)
        return;
    int y = height - taskbar_height;
    if (texture && texture->pixels && !classic_theme)
        graphics_draw_texture(texture, {0, y, width, taskbar_height});
    else if (classic_theme)
        draw_rect(0, y, width, taskbar_height, 0x48596a);
    else
        draw_rect(0, y, width, taskbar_height, glass);
    draw_rect(0, y, width, 1, 0xf4fbff);
    draw_rect(0, y + taskbar_height - 3, width, 3, 0x18334b);
    graphics_surface_fill_rounded(canvas, {12, y + 7, 39, 39}, 20, 0x123a71ff);
    graphics_surface_fill_rounded(canvas, {14, y + 8, 35, 20}, 17, 0x90c7f3a0);
    graphics_surface_fill_rounded(canvas, {18, y + 10, 27, 10}, 8, 0xc9edff64);
    graphics_surface_fill_rounded(canvas, {19, y + 18, 25, 21}, 12, 0x176abfff);
    draw_rect(25, y + 23, 7, 7, 0xeaf8ff);
    draw_rect(34, y + 22, 7, 7, 0xc8edff);
    draw_rect(24, y + 32, 7, 7, 0x9bd8ff);
    draw_rect(33, y + 31, 7, 7, 0xf2fbff);
    draw_string_transparent(58, y + 18, "DesktopOS", classic_theme ? white : ink);
}

void taskbar_draw_windows(graphics_surface_t *canvas, const WindowManager *manager,
                          const graphics_texture_t *icons, size_t icon_capacity, int taskbar_y) {
    if (!canvas || !manager || taskbar_y < 0)
        return;
    int count = manager->count;
    if (count < 0)
        return;
    if (count > max_windows)
        count = max_windows;
    for (int n = 0; n < count; n++) {
        int index = manager->order[n];
        if (index < 0 || index >= max_windows)
            continue;
        const Window &window = manager->windows[index];
        if (!window.visible)
            continue;
        const int x = 142 + n * 43;
        const bool focused = manager->focused == index;
        graphics_surface_fill_rounded(canvas, {x, taskbar_y + 6, 38, 39}, 7,
                                      focused ? 0x8fc8f26e : 0x618db850);
        if (icons && window.app < icon_capacity && icons[window.app].pixels)
            graphics_draw_texture(&icons[window.app], {x + 5, taskbar_y + 9, 28, 28});
        graphics_surface_fill_rounded(canvas, {x + 5, taskbar_y + 39, 28, 3}, 1,
                                      focused ? 0xf1fbffff : 0x31557280);
    }
}

TaskbarAction taskbar_hit_test(int x, int y, int screen_height, int taskbar_height,
                               int window_count) {
    if (taskbar_height <= 0 || screen_height < taskbar_height ||
        y < screen_height - taskbar_height || y >= screen_height || x < 0 || window_count < 0)
        return {TaskbarActionKind::none, -1};
    if (x < 60)
        return {TaskbarActionKind::open_start, -1};
    int64_t window_right = 142 + (int64_t)window_count * 43;
    if (window_count > 0 && x >= 142 && (int64_t)x < window_right)
        return {TaskbarActionKind::activate_window, (x - 142) / 43};
    return {TaskbarActionKind::none, -1};
}

bool taskbar_dispatch_click(int x, int y, int screen_height, int taskbar_height,
                            const WindowManager *manager, const TaskbarClickHandlers *handlers) {
    if (!manager || !handlers)
        return false;
    const TaskbarAction action =
        taskbar_hit_test(x, y, screen_height, taskbar_height, manager->count);
    if (action.kind == TaskbarActionKind::open_start) {
        if (!handlers->open_start)
            return false;
        handlers->open_start(handlers->context);
        return true;
    }
    if (action.kind != TaskbarActionKind::activate_window || !handlers->activate_window ||
        action.index < 0 || action.index >= manager->count || action.index >= max_windows)
        return false;
    const int window_slot = manager->order[action.index];
    if (window_slot < 0 || window_slot >= max_windows || !manager->windows[window_slot].visible)
        return false;
    handlers->activate_window(handlers->context, window_slot);
    return true;
}
} // namespace desktopos::gui
