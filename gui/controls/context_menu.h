#ifndef DESKTOPOS_GUI_CONTEXT_MENU_H
#define DESKTOPOS_GUI_CONTEXT_MENU_H

extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
enum class ContextMenuTarget { desktop, window };
enum class ContextMenuAction { none, open_start, refresh_desktop, restore_maximize, close_window };

struct ContextMenu {
    ContextMenuTarget target;
    graphics_rect_t bounds;
    int window_index;
    bool open;
};

using ContextMenuFillRect = void (*)(void *context, graphics_rect_t bounds, uint32_t color);
using ContextMenuDrawText = void (*)(void *context, int x, int y, const char *text,
                                     uint32_t foreground, uint32_t background);

void context_menu_init(ContextMenu *menu);
bool context_menu_open(ContextMenu *menu, ContextMenuTarget target, int window_index, int x, int y,
                       int screen_width, int screen_height, int taskbar_height);
void context_menu_close(ContextMenu *menu);
bool context_menu_is_open(const ContextMenu *menu);
graphics_rect_t context_menu_bounds(const ContextMenu *menu);
int context_menu_window(const ContextMenu *menu);
ContextMenuTarget context_menu_target(const ContextMenu *menu);
ContextMenuAction context_menu_action_at(const ContextMenu *menu, int x, int y);
void context_menu_draw(const ContextMenu *menu, void *context, ContextMenuFillRect fill_rect,
                       ContextMenuDrawText draw_text);
} // namespace desktopos::gui

#endif
