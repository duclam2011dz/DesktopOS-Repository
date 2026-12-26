#ifndef DESKTOPOS_GUI_EVENT_DISPATCHER_H
#define DESKTOPOS_GUI_EVENT_DISPATCHER_H

extern "C" {
#include <kernel/input.h>
}

namespace desktopos::gui {
struct EventQueue {
    void *context;
    bool (*pop_keyboard)(void *context, keyboard_event_t *event);
    bool (*pop_mouse)(void *context, mouse_event_t *event);
};

struct EventHandlers {
    void *context;
    void (*keyboard)(void *context, const keyboard_event_t *event);
    void (*mouse)(void *context, const mouse_event_t *event);
};

using after_keyboard_events = void (*)(void *context);

bool dispatch_events(const EventQueue *queue, const EventHandlers *handlers,
                     after_keyboard_events after_keyboard = nullptr);
bool dispatch_kernel_input(const EventHandlers *handlers);
} // namespace desktopos::gui

#endif
