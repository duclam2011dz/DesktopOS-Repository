#ifndef DESKTOPOS_GUI_BUTTON_WIDGET_H
#define DESKTOPOS_GUI_BUTTON_WIDGET_H

extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
using widget_action = void (*)(void *context);

struct ButtonWidget {
    const char *id;
    const char *label;
    graphics_rect_t bounds;
    widget_action action;
    void *context;
    bool enabled;
};

void button_widget_init(ButtonWidget *button, const char *id, const char *label,
                        graphics_rect_t bounds, widget_action action, void *context);
void button_widget_set_bounds(ButtonWidget *button, graphics_rect_t bounds);
void button_widget_set_label(ButtonWidget *button, const char *label);
bool button_widget_hit(const ButtonWidget *button, int x, int y);
bool button_widget_activate(ButtonWidget *button, int x, int y);
void button_widget_draw(const ButtonWidget *button, bool classic_theme);
} // namespace desktopos::gui

#endif
