#ifndef DESKTOPOS_GUI_APP_VIEWS_H
#define DESKTOPOS_GUI_APP_VIEWS_H

#include "widgets/button.h"
#include "widgets/list.h"
#include "widgets/text_field.h"
#include <desktopos/abi.h>
#include <kernel/types.h>

struct gui_app_view {
    const char *id;
    int x, y, width, height;
    const char *timezone;
    bool classic_theme;
    const char *const *terminal_lines;
    size_t terminal_line_count;
    uint64_t uptime_ticks;
    uint32_t framebuffer_width, framebuffer_height;
    desktopos::gui::ButtonWidget *settings_buttons;
    desktopos::gui::TextFieldWidget *terminal_input;
    desktopos::gui::ListWidget *explorer_apps;
    const desktopos_gui_command_t *user_commands;
    size_t user_command_count;
    bool user_app_running;
};

void gui_draw_app_view(const struct gui_app_view *view);

#endif
