#include "../gui/desktop_input.h"
#include <cassert>
#include <cstring>

namespace {
int opened_app = -1;
int focused_window = -1;
int closed_window = -1;
int maximized_window = -1;
int terminal_submits;
int start_toggles;
int log_count;
void open_app(void *, uint8_t app) { opened_app = app; }
void focus_window(void *, int index) { focused_window = index; }
void close_window(void *, int index) { closed_window = index; }
void toggle_maximize(void *, int index) { maximized_window = index; }
void submit_terminal(void *) { terminal_submits++; }
void capture_log(void *, const char *) { log_count++; }
void open_start(void *) { start_toggles++; }
void activate_taskbar(void *, int) {}
void button_action(void *context) { ++*static_cast<int *>(context); }
} // namespace

int main() {
    using namespace desktopos::gui;
    app_registry_t apps{};
    apps.count = 3;
    std::strcpy(apps.entries[0].id, "terminal");
    std::strcpy(apps.entries[0].name, "Terminal");
    std::strcpy(apps.entries[1].id, "about");
    std::strcpy(apps.entries[1].name, "About DesktopOS");
    std::strcpy(apps.entries[2].id, "settings");
    std::strcpy(apps.entries[2].name, "Settings");

    WindowManager windows{};
    window_manager_init(&windows);
    windows.count = 1;
    windows.focused = 0;
    windows.order[0] = 0;
    windows.windows[0] = {0, 100, 100, 300, 200, 0, 0, 0, 0, true, false, false};
    StartMenu start{};
    start_menu_init(&start);
    ContextMenu context{};
    context_menu_init(&context);
    ButtonWidget settings_buttons[2]{};
    int button_clicks = 0;
    button_widget_init(&settings_buttons[0], "settings-action", "Action", {400, 400, 50, 30},
                       button_action, &button_clicks);
    char command[32]{};
    TextFieldWidget terminal{};
    text_field_init(&terminal, "terminal-command", {}, command, sizeof(command));
    text_field_set_focus(&terminal, true);
    text_field_set_focus(&terminal, true);
    DesktopInputState state{};
    state.pointer_x = 150;
    state.pointer_y = 110;
    bool redraw = false;
    bool blur_valid = true;
    const TaskbarClickHandlers taskbar{nullptr, open_start, activate_taskbar};
    const DesktopInputCallbacks callbacks{nullptr,      open_app,        focus_window,
                                          close_window, toggle_maximize, submit_terminal,
                                          capture_log,  taskbar};
    DesktopInput input{&state,    &windows, &apps,       &start, &context, settings_buttons,
                       &terminal, &redraw,  &blur_valid, 52,     34,       callbacks};

    keyboard_event_t key{INPUT_KEY_T, 't', INPUT_MOD_CTRL | INPUT_MOD_ALT, true};
    desktop_input_handle_key(&input, &key);
    assert(opened_app == 0);
    key = {INPUT_KEY_A, 'a', 0, true};
    desktop_input_handle_key(&input, &key);
    assert(std::strcmp(command, "a") == 0 && redraw);
    key = {INPUT_KEY_ENTER, '\n', 0, true};
    desktop_input_handle_key(&input, &key);
    assert(terminal_submits == 1);
    key = {INPUT_KEY_ESCAPE, 0, 0, true};
    start_menu_open(&start);
    desktop_input_handle_key(&input, &key);
    assert(!start_menu_is_open(&start) && !context_menu_is_open(&context));

    redraw = false;
    mouse_event_t mouse{0, 0, 1};
    desktop_input_handle_mouse(&input, &mouse, 1024, 768);
    assert(state.dragging && state.drag_dx == 50 && state.drag_dy == 10);
    assert(focused_window == 0);
    mouse = {40, 20, 1};
    desktop_input_handle_mouse(&input, &mouse, 1024, 768);
    assert(windows.windows[0].x == 140 && windows.windows[0].y == 120);
    mouse = {0, 0, 0};
    desktop_input_handle_mouse(&input, &mouse, 1024, 768);
    assert(!state.dragging && !state.resizing && !blur_valid);

    state.pointer_x = 20;
    state.pointer_y = 730;
    mouse = {0, 0, 1};
    desktop_input_handle_mouse(&input, &mouse, 1024, 768);
    assert(start_toggles == 1);
    mouse = {0, 0, 0};
    desktop_input_handle_mouse(&input, &mouse, 1024, 768);
    state.pointer_x = 80;
    state.pointer_y = 80;
    mouse = {0, 0, 2};
    desktop_input_handle_mouse(&input, &mouse, 1024, 768);
    assert(context_menu_is_open(&context));

    state.left_down = false;
    state.pointer_x = context.bounds.x + 20;
    state.pointer_y = context.bounds.y + 10;
    mouse = {0, 0, 1};
    desktop_input_handle_mouse(&input, &mouse, 1024, 768);
    assert(!context_menu_is_open(&context) && start_menu_is_open(&start));
    assert(log_count >= 3);
    desktop_input_handle_mouse(nullptr, &mouse, 1024, 768);
    return 0;
}
