#ifndef DESKTOPOS_GUI_TEXT_FIELD_H
#define DESKTOPOS_GUI_TEXT_FIELD_H

#include "button.h"
extern "C" {
#include <kernel/input.h>
}

namespace desktopos::gui {
enum class TextFieldResult { ignored, changed, submitted };

struct TextFieldWidget {
    const char *id;
    graphics_rect_t bounds;
    char *buffer;
    size_t capacity;
    size_t length;
    bool enabled;
    bool focused;
};

void text_field_init(TextFieldWidget *field, const char *id, graphics_rect_t bounds, char *buffer,
                     size_t capacity);
void text_field_set_bounds(TextFieldWidget *field, graphics_rect_t bounds);
void text_field_set_focus(TextFieldWidget *field, bool focused);
bool text_field_hit(const TextFieldWidget *field, int x, int y);
TextFieldResult text_field_process_key(TextFieldWidget *field, const keyboard_event_t *event);
void text_field_draw(const TextFieldWidget *field, const char *prompt);
} // namespace desktopos::gui

#endif
