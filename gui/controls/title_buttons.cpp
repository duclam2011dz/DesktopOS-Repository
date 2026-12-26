extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {

void draw_title_buttons(int x, int y, int window_width, bool focused) {
    graphics_surface_t *canvas = graphics_framebuffer_surface();
    uint32_t idle = 0x60768a99;
    graphics_surface_fill_rounded(canvas, {x + window_width - 83, y + 5, 27, 22}, 4,
                                  focused ? 0x346b94b8 : idle);
    graphics_surface_fill_rounded(canvas, {x + window_width - 56, y + 5, 27, 22}, 3,
                                  focused ? 0x3985b2cc : idle);
    graphics_surface_fill_rounded(canvas, {x + window_width - 29, y + 5, 27, 22}, 4,
                                  focused ? 0xc53543e8 : 0x9a3b47d8);
    draw_line(x + window_width - 74, y + 16, x + window_width - 65, y + 16, 0xf7fbff);
    draw_rect(x + window_width - 47, y + 11, 9, 8, 0xf3f7fb);
    draw_rect(x + window_width - 46, y + 12, 7, 6, 0x567b9d);
    draw_line(x + window_width - 21, y + 10, x + window_width - 11, y + 20, 0xf7fbff);
    draw_line(x + window_width - 11, y + 10, x + window_width - 21, y + 20, 0xf7fbff);
}

} // namespace desktopos::gui
