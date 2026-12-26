#include "button.h"
extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
void button_widget_init(ButtonWidget *button, const char *id, const char *label,
                        graphics_rect_t bounds, widget_action action, void *context) {
    if (!button)
        return;
    *button = {id, label, bounds, action, context, true};
}

void button_widget_set_bounds(ButtonWidget *button, graphics_rect_t bounds) {
    if (button)
        button->bounds = bounds;
}

void button_widget_set_label(ButtonWidget *button, const char *label) {
    if (button)
        button->label = label;
}

bool button_widget_hit(const ButtonWidget *button, int x, int y) {
    if (!button || !button->enabled || button->bounds.width <= 0 || button->bounds.height <= 0)
        return false;
    return x >= button->bounds.x && y >= button->bounds.y &&
           x < button->bounds.x + button->bounds.width &&
           y < button->bounds.y + button->bounds.height;
}

bool button_widget_activate(ButtonWidget *button, int x, int y) {
    if (!button_widget_hit(button, x, y))
        return false;
    if (button->action)
        button->action(button->context);
    return true;
}

void button_widget_draw(const ButtonWidget *button, bool classic_theme) {
    if (!button || !button->enabled || button->bounds.width < 3 || button->bounds.height < 3)
        return;
    graphics_surface_t *canvas = graphics_framebuffer_surface();
    uint32_t top = classic_theme ? 0xc3d0dcff : 0xf9fdffff;
    uint32_t bottom = classic_theme ? 0x8b9cacff : 0x9bc6e8ff;
    uint32_t border = classic_theme ? 0x536c81 : 0x5683a6;
    graphics_surface_fill_rounded(canvas, button->bounds, 6, 0xdbe9f5ff);
    graphics_surface_gradient(canvas,
                              {button->bounds.x + 1, button->bounds.y + 1, button->bounds.width - 2,
                               button->bounds.height - 2},
                              top, bottom);
    draw_rect(button->bounds.x, button->bounds.y, button->bounds.width, 1, border);
    draw_rect(button->bounds.x, button->bounds.y + button->bounds.height - 1, button->bounds.width,
              1, border);
    draw_rect(button->bounds.x, button->bounds.y, 1, button->bounds.height, border);
    draw_rect(button->bounds.x + button->bounds.width - 1, button->bounds.y, 1,
              button->bounds.height, border);
    if (button->label) {
        int text_width = 0;
        while (button->label[text_width])
            text_width += 8;
        int x = button->bounds.x + (button->bounds.width - text_width) / 2;
        int y = button->bounds.y + (button->bounds.height - 16) / 2;
        if (x < button->bounds.x + 4)
            x = button->bounds.x + 4;
        draw_string_transparent(x, y, button->label, 0x14263d);
    }
}
} // namespace desktopos::gui
