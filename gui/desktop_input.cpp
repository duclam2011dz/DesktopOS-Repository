#include "desktop_input.h"

extern "C" {
#include <kernel/graphics.h>
#include <kernel/input.h>
}

namespace desktopos::gui {
namespace {
bool inside(int x, int y, int left, int top, int width, int height) {
    return x >= left && y >= top && x < left + width && y < top + height;
}

void log_message(DesktopInput *input, const char *message) {
    if (input->callbacks.log)
        input->callbacks.log(input->callbacks.context, message);
}

int app_index(const app_registry_t *registry, const char *id) {
    if (!registry || !id)
        return -1;
    const size_t count =
        registry->count < APP_MANIFEST_MAX_APPS ? registry->count : (size_t)APP_MANIFEST_MAX_APPS;
    for (size_t i = 0; i < count; i++) {
        size_t j = 0;
        while (id[j] && registry->entries[i].id[j] == id[j])
            j++;
        if (!id[j] && !registry->entries[i].id[j])
            return (int)i;
    }
    return -1;
}

bool app_is(const DesktopInput *input, uint8_t app, const char *id) {
    if (!input->apps || app >= input->apps->count || app >= APP_MANIFEST_MAX_APPS)
        return false;
    const char *entry_id = input->apps->entries[app].id;
    size_t i = 0;
    while (id[i] && entry_id[i] == id[i])
        i++;
    return !id[i] && !entry_id[i];
}

void open_start_app(void *context, const app_manifest_entry_t *entry) {
    auto *input = static_cast<DesktopInput *>(context);
    if (!input || !entry || !input->callbacks.open_app)
        return;
    const int index = app_index(input->apps, entry->id);
    if (index >= 0)
        input->callbacks.open_app(input->callbacks.context, (uint8_t)index);
}

void focus(DesktopInput *input, int index) {
    if (input->callbacks.focus_window)
        input->callbacks.focus_window(input->callbacks.context, index);
}

void open_app(DesktopInput *input, uint8_t app) {
    if (input->callbacks.open_app)
        input->callbacks.open_app(input->callbacks.context, app);
}

int bounded_window_count(const WindowManager *manager) {
    if (!manager || manager->count <= 0)
        return 0;
    return manager->count > max_windows ? max_windows : manager->count;
}

int window_at(const DesktopInput *input, int x, int y) {
    const int count = bounded_window_count(input->windows);
    for (int n = count - 1; n >= 0; n--) {
        const int index = input->windows->order[n];
        if (index < 0 || index >= max_windows)
            continue;
        const Window &window = input->windows->windows[index];
        if (window.visible && !window.minimized &&
            inside(x, y, window.x, window.y, window.w, window.h))
            return index;
    }
    return -1;
}
} // namespace

void desktop_input_handle_key(DesktopInput *input, const keyboard_event_t *event) {
    if (!input || !input->state || !input->windows || !input->start_menu || !input->context_menu ||
        !input->terminal_input || !input->redraw_windows || !event || !event->pressed)
        return;
    if ((event->modifiers & (INPUT_MOD_CTRL | INPUT_MOD_ALT)) == (INPUT_MOD_CTRL | INPUT_MOD_ALT) &&
        (event->key == INPUT_KEY_T || event->ascii == 't' || event->ascii == 'T')) {
        const int terminal = app_index(input->apps, "terminal");
        if (terminal >= 0)
            open_app(input, (uint8_t)terminal);
        return;
    }
    if (event->key == INPUT_KEY_ESCAPE) {
        start_menu_close(input->start_menu);
        context_menu_close(input->context_menu);
        *input->redraw_windows = true;
        return;
    }
    const int focused = input->windows->focused;
    if (focused < 0 || focused >= max_windows || !input->windows->windows[focused].visible ||
        !app_is(input, input->windows->windows[focused].app, "terminal"))
        return;
    const TextFieldResult result = text_field_process_key(input->terminal_input, event);
    if (result == TextFieldResult::ignored)
        return;
    *input->redraw_windows = true;
    if (result == TextFieldResult::submitted && input->callbacks.submit_terminal)
        input->callbacks.submit_terminal(input->callbacks.context);
}

void desktop_input_handle_mouse(DesktopInput *input, const mouse_event_t *event, int screen_width,
                                int screen_height) {
    if (!input || !input->state || !input->windows || !input->apps || !input->start_menu ||
        !input->context_menu || !input->redraw_windows || !event || screen_width <= 0 ||
        screen_height <= 0 || input->taskbar_height <= 0 || screen_height < input->taskbar_height)
        return;

    DesktopInputState &state = *input->state;
    const int work_height = screen_height - input->taskbar_height;
    state.pointer_x += event->dx;
    state.pointer_y += event->dy;
    if (state.pointer_x < 0)
        state.pointer_x = 0;
    if (state.pointer_y < 0)
        state.pointer_y = 0;
    if (state.pointer_x >= screen_width)
        state.pointer_x = screen_width - 1;
    if (state.pointer_y >= screen_height)
        state.pointer_y = screen_height - 1;
    if (event->dx || event->dy)
        *input->redraw_windows = true;
    if (!state.pointer_logged && (event->dx || event->dy)) {
        state.pointer_logged = true;
        log_message(input, "GUI pointer moved");
    }

    const bool down = (event->buttons & 1) != 0;
    const bool right = (event->buttons & 2) != 0;
    const int focused = input->windows->focused;
    if (state.dragging && down && focused >= 0 && focused < max_windows) {
        Window &window = input->windows->windows[focused];
        if (window.visible) {
            window.x = state.pointer_x - state.drag_dx;
            window.y = state.pointer_y - state.drag_dy;
            if (window.x < 0)
                window.x = 0;
            if (window.y < 0)
                window.y = 0;
            if (window.x + window.w > screen_width)
                window.x = screen_width - window.w;
            if (window.y + window.h > work_height)
                window.y = work_height - window.h;
            *input->redraw_windows = true;
        }
    }
    if (state.resizing && down && focused >= 0 && focused < max_windows) {
        Window &window = input->windows->windows[focused];
        if (window.visible) {
            window.w = state.pointer_x - window.x;
            window.h = state.pointer_y - window.y;
            if (window.w < 260)
                window.w = 260;
            if (window.h < 150)
                window.h = 150;
            if (window.x + window.w > screen_width)
                window.w = screen_width - window.x;
            if (window.y + window.h > work_height)
                window.h = work_height - window.y;
            *input->redraw_windows = true;
        }
    }

    if (down && !state.left_down) {
        if (context_menu_is_open(input->context_menu)) {
            const int target = context_menu_window(input->context_menu);
            const ContextMenuAction action =
                context_menu_action_at(input->context_menu, state.pointer_x, state.pointer_y);
            if (context_menu_target(input->context_menu) == ContextMenuTarget::desktop &&
                action == ContextMenuAction::open_start) {
                start_menu_open(input->start_menu);
                log_message(input, "GUI_START_MENU_OPENED");
            } else if (target >= 0 && action == ContextMenuAction::restore_maximize &&
                       input->callbacks.toggle_maximize) {
                input->callbacks.toggle_maximize(input->callbacks.context, target);
            } else if (target >= 0 && action == ContextMenuAction::close_window &&
                       input->callbacks.close_window) {
                input->callbacks.close_window(input->callbacks.context, target);
            }
            context_menu_close(input->context_menu);
            *input->redraw_windows = true;
        } else if (state.pointer_y >= work_height) {
            (void)taskbar_dispatch_click(state.pointer_x, state.pointer_y, screen_height,
                                         input->taskbar_height, input->windows,
                                         &input->callbacks.taskbar);
        } else if (start_menu_is_open(input->start_menu) &&
                   start_menu_contains(start_menu_bounds(screen_height, input->taskbar_height),
                                       state.pointer_x, state.pointer_y)) {
            (void)start_menu_activate(
                input->start_menu, start_menu_bounds(screen_height, input->taskbar_height),
                state.pointer_x, state.pointer_y, input->apps, open_start_app, input);
        } else {
            const int target = window_at(input, state.pointer_x, state.pointer_y);
            if (target >= 0) {
                Window &window = input->windows->windows[target];
                focus(input, target);
                if (inside(state.pointer_x, state.pointer_y, window.x + window.w - 29, window.y + 5,
                           25, 25)) {
                    if (input->callbacks.close_window)
                        input->callbacks.close_window(input->callbacks.context, target);
                } else if (inside(state.pointer_x, state.pointer_y, window.x + window.w - 57,
                                  window.y + 5, 24, 25)) {
                    if (input->callbacks.toggle_maximize)
                        input->callbacks.toggle_maximize(input->callbacks.context, target);
                } else if (inside(state.pointer_x, state.pointer_y, window.x + window.w - 14,
                                  window.y + window.h - 14, 14, 14)) {
                    state.resizing = true;
                } else if (window.maximized && inside(state.pointer_x, state.pointer_y, window.x,
                                                      window.y, window.w, input->title_height)) {
                    if (input->callbacks.toggle_maximize)
                        input->callbacks.toggle_maximize(input->callbacks.context, target);
                    state.drag_dx = window.w / 2;
                    state.drag_dy = input->title_height / 2;
                    state.dragging = true;
                } else if (inside(state.pointer_x, state.pointer_y, window.x, window.y, window.w,
                                  input->title_height)) {
                    state.drag_dx = state.pointer_x - window.x;
                    state.drag_dy = state.pointer_y - window.y;
                    state.dragging = true;
                    log_message(input, "GUI_WINDOW_DRAG_STARTED");
                } else if (app_is(input, window.app, "settings") && input->settings_buttons) {
                    if (!button_widget_activate(&input->settings_buttons[0], state.pointer_x,
                                                state.pointer_y))
                        (void)button_widget_activate(&input->settings_buttons[1], state.pointer_x,
                                                     state.pointer_y);
                }
            } else {
                const size_t count = input->apps->count < APP_MANIFEST_MAX_APPS
                                         ? input->apps->count
                                         : (size_t)APP_MANIFEST_MAX_APPS;
                for (size_t app = 0; app < count; app++) {
                    if (inside(state.pointer_x, state.pointer_y, 12, 24 + (int)app * 94, 82, 78)) {
                        open_app(input, (uint8_t)app);
                        break;
                    }
                }
            }
        }
    }

    if (right && !state.right_down && !context_menu_is_open(input->context_menu)) {
        start_menu_close(input->start_menu);
        state.dragging = false;
        state.resizing = false;
        const int target = window_at(input, state.pointer_x, state.pointer_y);
        if (target < 0 && state.pointer_y < work_height) {
            (void)context_menu_open(input->context_menu, ContextMenuTarget::desktop, -1,
                                    state.pointer_x, state.pointer_y, screen_width, screen_height,
                                    input->taskbar_height);
            *input->redraw_windows = true;
            log_message(input, "GUI desktop context menu opened");
        } else if (target >= 0) {
            focus(input, target);
            (void)context_menu_open(input->context_menu, ContextMenuTarget::window, target,
                                    state.pointer_x, state.pointer_y, screen_width, screen_height,
                                    input->taskbar_height);
            *input->redraw_windows = true;
            log_message(input, "GUI context menu opened");
        }
    }
    if (!down) {
        if (state.dragging)
            log_message(input, "GUI_WINDOW_DRAG_COMPLETE");
        state.dragging = false;
        state.resizing = false;
        if (input->taskbar_blur_valid)
            *input->taskbar_blur_valid = false;
    }
    state.left_down = down;
    state.right_down = right;
}
} // namespace desktopos::gui
