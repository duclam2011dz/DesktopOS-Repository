#ifndef DESKTOPOS_GUI_DESKTOP_INPUT_H
#define DESKTOPOS_GUI_DESKTOP_INPUT_H

#include "controls/context_menu.h"
#include "start_menu.h"
#include "taskbar.h"
#include "widgets/button.h"
#include "widgets/text_field.h"

namespace desktopos::gui {
struct DesktopInputState {
    int pointer_x;
    int pointer_y;
    int drag_dx;
    int drag_dy;
    bool dragging;
    bool resizing;
    bool left_down;
    bool right_down;
    bool pointer_logged;
};

struct DesktopInputCallbacks {
    void *context;
    void (*open_app)(void *context, uint8_t app);
    void (*focus_window)(void *context, int index);
    void (*close_window)(void *context, int index);
    void (*toggle_maximize)(void *context, int index);
    void (*submit_terminal)(void *context);
    void (*log)(void *context, const char *message);
    TaskbarClickHandlers taskbar;
};

struct DesktopInput {
    DesktopInputState *state;
    WindowManager *windows;
    const app_registry_t *apps;
    StartMenu *start_menu;
    ContextMenu *context_menu;
    ButtonWidget *settings_buttons;
    TextFieldWidget *terminal_input;
    bool *redraw_windows;
    bool *taskbar_blur_valid;
    int taskbar_height;
    int title_height;
    DesktopInputCallbacks callbacks;
};

void desktop_input_handle_key(DesktopInput *input, const keyboard_event_t *event);
void desktop_input_handle_mouse(DesktopInput *input, const mouse_event_t *event, int screen_width,
                                int screen_height);
} // namespace desktopos::gui

#endif
