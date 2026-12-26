#include "user_app_view.h"

extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
namespace {
constexpr int title_height = 34;
}

bool gui_draw_user_app_frame(const gui_app_view *view) {
    if (!view || !view->user_commands || !view->user_command_count || view->width <= 20 ||
        view->height <= title_height + 20)
        return false;
    size_t count = view->user_command_count;
    if (count > DESKTOPOS_GUI_MAX_COMMANDS)
        count = DESKTOPOS_GUI_MAX_COMMANDS;
    graphics_surface_t *canvas = graphics_framebuffer_surface();
    if (!canvas)
        return false;
    const graphics_rect_t previous_clip = canvas->clip;
    const graphics_rect_t body = {view->x + 10, view->y + title_height + 10, view->width - 20,
                                  view->height - title_height - 20};
    graphics_surface_set_clip(canvas, body);
    for (size_t i = 0; i < count; i++) {
        const desktopos_gui_command_t &command = view->user_commands[i];
        const int x = body.x + command.x;
        const int y = body.y + command.y;
        if (command.type == DESKTOPOS_GUI_FILL_RECT && command.width > 0 && command.height > 0 &&
            command.width <= 4096 && command.height <= 4096) {
            draw_rect(x, y, command.width, command.height, command.color);
        } else if (command.type == DESKTOPOS_GUI_DRAW_TEXT) {
            bool terminated = false;
            for (size_t j = 0; j < sizeof(command.text); j++)
                if (!command.text[j]) {
                    terminated = true;
                    break;
                }
            if (terminated)
                draw_string_transparent(x, y, command.text, command.color);
        }
    }
    graphics_surface_set_clip(canvas, previous_clip);
    return true;
}
} // namespace desktopos::gui
