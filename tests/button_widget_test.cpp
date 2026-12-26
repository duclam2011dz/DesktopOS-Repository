#include "../gui/widgets/button.h"
#include <cassert>
#include <string_view>

namespace {
int activation_count;
void activated(void *context) {
    assert(context == &activation_count);
    activation_count++;
}
} // namespace

int main() {
    desktopos::gui::ButtonWidget button{};
    desktopos::gui::button_widget_init(&button, "apply", "Apply", {10, 20, 80, 30}, activated,
                                       &activation_count);
    assert(button.id == std::string_view("apply"));
    assert(desktopos::gui::button_widget_hit(&button, 10, 20));
    assert(desktopos::gui::button_widget_hit(&button, 89, 49));
    assert(!desktopos::gui::button_widget_hit(&button, 90, 49));
    assert(!desktopos::gui::button_widget_hit(&button, 89, 50));
    assert(!desktopos::gui::button_widget_activate(&button, 9, 20));
    assert(activation_count == 0);
    assert(desktopos::gui::button_widget_activate(&button, 45, 35));
    assert(activation_count == 1);
    button.enabled = false;
    assert(!desktopos::gui::button_widget_hit(&button, 45, 35));
    assert(!desktopos::gui::button_widget_activate(&button, 45, 35));
    assert(activation_count == 1);
    desktopos::gui::button_widget_set_bounds(&button, {1, 2, 0, 10});
    assert(!desktopos::gui::button_widget_hit(&button, 1, 2));
    return 0;
}
