#include "../gui/event_dispatcher.h"
#include <cassert>

namespace {
struct FakeInput {
    keyboard_event_t keyboard[3];
    mouse_event_t mouse[3];
    size_t keyboard_count, mouse_count, keyboard_cursor, mouse_cursor;
    char sequence[8];
    size_t sequence_size;
};

bool pop_keyboard(void *context, keyboard_event_t *event) {
    auto &fake = *static_cast<FakeInput *>(context);
    if (fake.keyboard_cursor == fake.keyboard_count)
        return false;
    *event = fake.keyboard[fake.keyboard_cursor++];
    return true;
}

bool pop_mouse(void *context, mouse_event_t *event) {
    auto &fake = *static_cast<FakeInput *>(context);
    if (fake.mouse_cursor == fake.mouse_count)
        return false;
    *event = fake.mouse[fake.mouse_cursor++];
    return true;
}

void key_handler(void *context, const keyboard_event_t *event) {
    auto &fake = *static_cast<FakeInput *>(context);
    fake.sequence[fake.sequence_size++] = (char)event->ascii;
}

void mouse_handler(void *context, const mouse_event_t *event) {
    auto &fake = *static_cast<FakeInput *>(context);
    fake.sequence[fake.sequence_size++] = event->buttons ? 'M' : 'm';
}

void keyboard_sync(void *context) {
    auto &fake = *static_cast<FakeInput *>(context);
    fake.sequence[fake.sequence_size++] = '|';
}
} // namespace

int main() {
    FakeInput fake{};
    fake.keyboard[0] = {INPUT_KEY_A, 'a', 0, true};
    fake.keyboard[1] = {INPUT_KEY_B, 'B', INPUT_MOD_SHIFT, true};
    fake.mouse[0] = {3, -2, 1};
    fake.mouse[1] = {0, 0, 0};
    fake.keyboard_count = 2;
    fake.mouse_count = 2;
    const desktopos::gui::EventQueue queue = {&fake, pop_keyboard, pop_mouse};
    const desktopos::gui::EventHandlers handlers = {&fake, key_handler, mouse_handler};
    assert(desktopos::gui::dispatch_events(&queue, &handlers, keyboard_sync));
    assert(fake.sequence_size == 5);
    assert(fake.sequence[0] == 'a' && fake.sequence[1] == 'B' && fake.sequence[2] == '|');
    assert(fake.sequence[3] == 'M' && fake.sequence[4] == 'm');
    assert(fake.keyboard_cursor == fake.keyboard_count && fake.mouse_cursor == fake.mouse_count);
    assert(!desktopos::gui::dispatch_events(&queue, &handlers, keyboard_sync));
    assert(!desktopos::gui::dispatch_events(nullptr, &handlers));
    assert(!desktopos::gui::dispatch_events(&queue, nullptr));
    return 0;
}
