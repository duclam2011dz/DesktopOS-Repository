#include "desktop_shell.h"
#include "desktop_icons.h"

extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
namespace {
constexpr uint32_t pointer_outline = 0x05080d;
constexpr uint32_t pointer_fill = 0xf7fbff;

bool overlaps(graphics_rect_t a, graphics_rect_t b) {
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
}

void restore_icon_footprint(void *context, graphics_rect_t bounds) {
    auto *scene = static_cast<DesktopShellScene *>(context);
    if (!scene || !scene->restore_background)
        return;
    scene->restore_background(scene->render_context, graphics_framebuffer_surface(), bounds);
}

void draw_context_fill(void *, graphics_rect_t bounds, uint32_t color) {
    draw_rect(bounds.x, bounds.y, bounds.width, bounds.height, color);
}

void draw_context_text(void *, int x, int y, const char *text, uint32_t foreground,
                       uint32_t background) {
    draw_string(x, y, text, foreground, background);
}

void restore(DesktopShellScene *scene, graphics_surface_t *canvas, graphics_rect_t bounds) {
    if (scene->restore_background)
        scene->restore_background(scene->render_context, canvas, bounds);
}
} // namespace

bool desktop_shell_render(DesktopShellScene *scene, bool clock_refresh) {
    if (!scene || !scene->state || !scene->window_manager || !scene->start_menu ||
        !scene->context_menu || !scene->clock || !scene->apps || !scene->icons ||
        !scene->restore_background || !scene->draw_window || !scene->draw_taskbar_backdrop ||
        scene->taskbar_height <= 0)
        return false;

    DesktopShellSceneState &state = *scene->state;
    const int width = (int)graphics_width();
    const int height = (int)graphics_height();
    graphics_surface_t *canvas = graphics_framebuffer_surface();
    if (!canvas || width <= 0 || height < scene->taskbar_height)
        return false;

    const int taskbar_y = height - scene->taskbar_height;
    const bool first_frame = !state.initial_scene;
    if (first_frame) {
        state.initial_scene = true;
        state.redraw_windows = true;
    }
    const bool pointer_moved =
        state.previous_pointer_valid && (scene->pointer_x != state.previous_pointer.x ||
                                         scene->pointer_y != state.previous_pointer.y);
    const graphics_rect_t pointer = {scene->pointer_x, scene->pointer_y, 24, 24};
    bool pointer_over_window = false;
    for (int i = 0; i < max_windows; i++) {
        const Window &window = scene->window_manager->windows[i];
        if (window.visible && !window.minimized &&
            overlaps(pointer, {window.x - 8, window.y - 6, window.w + 16, window.h + 18})) {
            pointer_over_window = true;
            break;
        }
    }

    const bool redraw_windows =
        state.redraw_windows || pointer_moved || (clock_refresh && pointer_over_window) ||
        state.previous_start || start_menu_is_open(scene->start_menu) ||
        state.previous_context_open || context_menu_is_open(scene->context_menu);
    const bool redraw_pointer = pointer_moved || redraw_windows || scene->pointer_y >= taskbar_y;
    if (redraw_windows) {
        for (int i = 0; i < state.previous_window_count; i++)
            restore(scene, canvas, state.previous_windows[i]);
        state.previous_window_count = 0;
    }
    if (state.previous_pointer_valid && redraw_pointer)
        restore(scene, canvas, state.previous_pointer);
    if (pointer_moved)
        restore(scene, canvas, pointer);
    if (state.previous_start) {
        const graphics_rect_t bounds = start_menu_bounds(height, scene->taskbar_height);
        restore(scene, canvas, {bounds.x - 4, bounds.y - 4, bounds.width + 8, bounds.height + 8});
    }
    if (state.previous_context_open)
        restore(scene, canvas, state.previous_context);
    if (first_frame)
        restore(scene, canvas, {0, 0, width, height});
    else
        restore(scene, canvas, {0, taskbar_y, width, scene->taskbar_height});

    if (redraw_windows) {
        desktop_icons_restore(scene->apps, restore_icon_footprint, scene);
        desktop_icons_draw(scene->apps, scene->icons, scene->icon_capacity);
        const int count =
            scene->window_manager->count > max_windows ? max_windows : scene->window_manager->count;
        for (int n = 0; n < count; n++) {
            const int index = scene->window_manager->order[n];
            if (index < 0 || index >= max_windows)
                continue;
            Window &window = scene->window_manager->windows[index];
            if (!window.visible || window.minimized)
                continue;
            if (state.previous_window_count < max_windows)
                state.previous_windows[state.previous_window_count++] = {
                    window.x - 8, window.y - 6, window.w + 16, window.h + 18};
            scene->draw_window(scene->render_context, window, index);
        }
        state.redraw_windows = false;
    }

    scene->draw_taskbar_backdrop(scene->render_context, canvas, width, taskbar_y);
    taskbar_draw_base(canvas, scene->taskbar_texture, width, height, scene->taskbar_height,
                      scene->classic_theme);
    if (start_menu_is_open(scene->start_menu))
        start_menu_draw(canvas, scene->apps, scene->icons, height, scene->taskbar_height);
    context_menu_draw(scene->context_menu, nullptr, draw_context_fill, draw_context_text);
    taskbar_draw_windows(canvas, scene->window_manager, scene->icons, scene->icon_capacity,
                         taskbar_y);
    taskbar_clock_update(scene->clock);
    taskbar_clock_draw(scene->clock, width, height, scene->taskbar_height);

    if (redraw_pointer) {
        if (scene->cursor && scene->cursor->pixels) {
            graphics_draw_texture(scene->cursor, pointer);
        } else {
            draw_line(scene->pointer_x, scene->pointer_y, scene->pointer_x, scene->pointer_y + 13,
                      pointer_outline);
            draw_line(scene->pointer_x + 1, scene->pointer_y + 1, scene->pointer_x + 7,
                      scene->pointer_y + 8, pointer_fill);
        }
    }

    state.previous_pointer = pointer;
    state.previous_pointer_valid = true;
    state.previous_start = start_menu_is_open(scene->start_menu);
    state.previous_context = context_menu_bounds(scene->context_menu);
    state.previous_context_open = context_menu_is_open(scene->context_menu);
    if (first_frame)
        graphics_dirty_reset((uint32_t)width, (uint32_t)height);
    graphics_present();
    return first_frame;
}
} // namespace desktopos::gui
