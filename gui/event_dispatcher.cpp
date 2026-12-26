#include "event_dispatcher.h"
extern "C" {
#include <kernel/input.h>
}

namespace desktopos::gui {
bool dispatch_events(const EventQueue *queue, const EventHandlers *handlers,
                     after_keyboard_events after_keyboard) {
    if (!queue || !handlers || !queue->pop_keyboard || !queue->pop_mouse)
        return false;
    bool changed = false;
    keyboard_event_t keyboard{};
    while (queue->pop_keyboard(queue->context, &keyboard)) {
        if (handlers->keyboard)
            handlers->keyboard(handlers->context, &keyboard);
        changed = true;
    }
    if (after_keyboard)
        after_keyboard(handlers->context);
    mouse_event_t mouse{};
    while (queue->pop_mouse(queue->context, &mouse)) {
        if (handlers->mouse)
            handlers->mouse(handlers->context, &mouse);
        changed = true;
    }
    return changed;
}

namespace {
bool pop_keyboard(void *, keyboard_event_t *event) { return keyboard_event_pop(event); }
bool pop_mouse(void *, mouse_event_t *event) { return mouse_event_pop(event); }
void sync_keyboard(void *) { input_sync_keyboard_leds(); }
} // namespace

bool dispatch_kernel_input(const EventHandlers *handlers) {
    input_process();
    input_log_irq_progress();
    const EventQueue queue = {nullptr, pop_keyboard, pop_mouse};
    return dispatch_events(&queue, handlers, sync_keyboard);
}
} // namespace desktopos::gui
