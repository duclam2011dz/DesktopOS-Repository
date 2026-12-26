#include "../gui/widgets/text_field.h"
#include <cassert>
#include <cstring>

extern "C" void draw_string_transparent(int, int, const char *, uint32_t) {}

int main() {
    char buffer[5];
    desktopos::gui::TextFieldWidget field{};
    desktopos::gui::text_field_init(&field, "query", {10, 20, 60, 24}, buffer, sizeof(buffer));
    assert(field.enabled && !field.focused && field.length == 0);
    assert(desktopos::gui::text_field_hit(&field, 10, 20));
    assert(desktopos::gui::text_field_hit(&field, 69, 43));
    assert(!desktopos::gui::text_field_hit(&field, 70, 43));

    keyboard_event_t key{INPUT_KEY_A, 'a', 0, true};
    assert(desktopos::gui::text_field_process_key(&field, &key) ==
           desktopos::gui::TextFieldResult::ignored);
    desktopos::gui::text_field_set_focus(&field, true);
    key.pressed = false;
    assert(desktopos::gui::text_field_process_key(&field, &key) ==
           desktopos::gui::TextFieldResult::ignored);
    key.pressed = true;
    assert(desktopos::gui::text_field_process_key(&field, &key) ==
           desktopos::gui::TextFieldResult::changed);
    key = {INPUT_KEY_B, 'B', INPUT_MOD_SHIFT, true};
    assert(desktopos::gui::text_field_process_key(&field, &key) ==
           desktopos::gui::TextFieldResult::changed);
    assert(field.length == 2 && std::strcmp(buffer, "aB") == 0);

    key = {INPUT_KEY_BACKSPACE, 0, 0, true};
    assert(desktopos::gui::text_field_process_key(&field, &key) ==
           desktopos::gui::TextFieldResult::changed);
    assert(field.length == 1 && std::strcmp(buffer, "a") == 0);
    key = {INPUT_KEY_ENTER, '\n', 0, true};
    assert(desktopos::gui::text_field_process_key(&field, &key) ==
           desktopos::gui::TextFieldResult::submitted);
    key = {INPUT_KEY_C, 'c', 0, true};
    assert(desktopos::gui::text_field_process_key(&field, &key) ==
           desktopos::gui::TextFieldResult::changed);
    key = {INPUT_KEY_D, 'd', 0, true};
    assert(desktopos::gui::text_field_process_key(&field, &key) ==
           desktopos::gui::TextFieldResult::changed);
    key = {INPUT_KEY_E, 'e', 0, true};
    assert(desktopos::gui::text_field_process_key(&field, &key) ==
           desktopos::gui::TextFieldResult::changed);
    assert(std::strcmp(buffer, "acde") == 0);
    key = {INPUT_KEY_F, 'f', 0, true};
    assert(desktopos::gui::text_field_process_key(&field, &key) ==
           desktopos::gui::TextFieldResult::ignored);

    desktopos::gui::text_field_set_focus(&field, false);
    assert(desktopos::gui::text_field_process_key(&field, &key) ==
           desktopos::gui::TextFieldResult::ignored);
    desktopos::gui::text_field_set_bounds(&field, {1, 2, 0, 10});
    assert(!desktopos::gui::text_field_hit(&field, 1, 2));
    desktopos::gui::text_field_init(&field, "disabled", {}, nullptr, 0);
    assert(!field.enabled && !desktopos::gui::text_field_hit(&field, 0, 0));
    return 0;
}
