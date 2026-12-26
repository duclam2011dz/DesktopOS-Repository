#include "text_field.h"
extern "C" {
#include <kernel/graphics.h>
#include <kernel/string.h>
}

namespace desktopos::gui {
void text_field_init(TextFieldWidget *field, const char *id, graphics_rect_t bounds, char *buffer,
                     size_t capacity) {
    if (!field)
        return;
    *field = {id, bounds, buffer, capacity, 0, buffer && capacity, false};
    if (buffer && capacity)
        buffer[0] = 0;
}

void text_field_set_bounds(TextFieldWidget *field, graphics_rect_t bounds) {
    if (field)
        field->bounds = bounds;
}

void text_field_set_focus(TextFieldWidget *field, bool focused) {
    if (field)
        field->focused = focused && field->enabled;
}

bool text_field_hit(const TextFieldWidget *field, int x, int y) {
    if (!field || !field->enabled || field->bounds.width <= 0 || field->bounds.height <= 0)
        return false;
    return x >= field->bounds.x && y >= field->bounds.y &&
           x < field->bounds.x + field->bounds.width && y < field->bounds.y + field->bounds.height;
}

TextFieldResult text_field_process_key(TextFieldWidget *field, const keyboard_event_t *event) {
    if (!field || !event || !field->enabled || !field->focused || !event->pressed)
        return TextFieldResult::ignored;
    if (event->key == INPUT_KEY_ENTER)
        return TextFieldResult::submitted;
    if (event->key == INPUT_KEY_BACKSPACE) {
        if (!field->length)
            return TextFieldResult::ignored;
        field->buffer[--field->length] = 0;
        return TextFieldResult::changed;
    }
    if (event->ascii < 32 || event->ascii >= 127 || field->length + 1 >= field->capacity)
        return TextFieldResult::ignored;
    field->buffer[field->length++] = (char)event->ascii;
    field->buffer[field->length] = 0;
    return TextFieldResult::changed;
}

void text_field_draw(const TextFieldWidget *field, const char *prompt) {
    if (!field || !field->enabled || field->bounds.width < 4 || field->bounds.height < 4)
        return;
    int y = field->bounds.y + field->bounds.height / 2 - 5;
    draw_string_transparent(field->bounds.x + 8, y, prompt ? prompt : "", 0xf7fbff);
    int text_x = field->bounds.x + 8 + (prompt ? (int)strlen(prompt) * 8 : 0);
    draw_string_transparent(text_x, y, field->buffer, 0xf7fbff);
}
} // namespace desktopos::gui
