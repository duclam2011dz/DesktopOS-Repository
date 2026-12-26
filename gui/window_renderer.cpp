#include "window_renderer.h"
#include "controls/title_buttons.h"
extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
namespace {
constexpr int title_height = 34;
constexpr uint32_t ink = 0x14263d;
} // namespace

void window_renderer_draw(const gui_app_view *view, const char *title,
                          const graphics_texture_t *icon, bool focused, bool classic_theme) {
    if (!view || !title || view->width <= 0 || view->height <= title_height)
        return;

    const int x = view->x;
    const int y = view->y;
    const int width = view->width;
    const int height = view->height;
    graphics_surface_t *canvas = graphics_framebuffer_surface();
    graphics_surface_fill_rounded(canvas, {x - 7, y - 5, width + 14, height + 16}, 12, 0x020a1648);
    graphics_surface_fill_rounded(canvas, {x - 2, y - 2, width + 4, height + 4}, 8,
                                  focused ? 0xe4f2ffff : 0xa8c2d7ff);
    draw_rect(x, y, width, height, 0xeaf1f8);
    if (classic_theme)
        draw_rect(x, y, width, title_height, focused ? 0x334e65 : 0x687987);
    else
        graphics_surface_gradient(canvas, {x + 2, y + 2, width - 4, title_height - 2},
                                  focused ? 0xa9d8f8ee : 0x93b5d0e8,
                                  focused ? 0x3a78a9f4 : 0x577b9dc8);
    if (icon && icon->pixels)
        graphics_draw_texture(icon, {x + 7, y + 5, 24, 24});
    draw_string_transparent(x + 36, y + 10, title, ink);
    draw_title_buttons(x, y, width, focused);
    gui_draw_app_view(view);
    draw_rect(x, y + title_height, 1, height - title_height, 0xb6c8d8);
    draw_rect(x + width - 1, y + title_height, 1, height - title_height, 0xb6c8d8);
    draw_rect(x, y + height - 1, width, 1, 0x8da6bb);
    draw_line(x + width - 13, y + height - 5, x + width - 5, y + height - 13, 0x58738d);
}
} // namespace desktopos::gui
