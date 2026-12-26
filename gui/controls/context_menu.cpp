#include "context_menu.h"

namespace desktopos::gui {
namespace {
constexpr int menu_width = 176;
constexpr int menu_height = 68;
constexpr int item_height = 34;

bool contains(graphics_rect_t bounds, int x, int y) {
    return x >= bounds.x && y >= bounds.y && x < bounds.x + bounds.width &&
           y < bounds.y + bounds.height;
}
} // namespace

void context_menu_init(ContextMenu *menu) {
    if (menu)
        *menu = {ContextMenuTarget::desktop, {0, 0, 0, 0}, -1, false};
}

bool context_menu_open(ContextMenu *menu, ContextMenuTarget target, int window_index, int x, int y,
                       int screen_width, int screen_height, int taskbar_height) {
    if (!menu || screen_width <= 0 || screen_height <= taskbar_height || taskbar_height < 0 ||
        (target == ContextMenuTarget::window && window_index < 0))
        return false;
    int max_x = screen_width - menu_width;
    int max_y = screen_height - taskbar_height - menu_height;
    if (x > max_x)
        x = max_x;
    if (y > max_y)
        y = max_y;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    *menu = {target,
             {x, y, menu_width, menu_height},
             target == ContextMenuTarget::window ? window_index : -1,
             true};
    return true;
}

void context_menu_close(ContextMenu *menu) {
    if (menu)
        menu->open = false;
}

bool context_menu_is_open(const ContextMenu *menu) { return menu && menu->open; }

graphics_rect_t context_menu_bounds(const ContextMenu *menu) {
    return menu && menu->open ? menu->bounds : graphics_rect_t{0, 0, 0, 0};
}

int context_menu_window(const ContextMenu *menu) {
    return menu && menu->open && menu->target == ContextMenuTarget::window ? menu->window_index
                                                                           : -1;
}

ContextMenuTarget context_menu_target(const ContextMenu *menu) {
    return menu ? menu->target : ContextMenuTarget::desktop;
}

ContextMenuAction context_menu_action_at(const ContextMenu *menu, int x, int y) {
    if (!menu || !menu->open || !contains(menu->bounds, x, y))
        return ContextMenuAction::none;
    bool first = y < menu->bounds.y + item_height;
    if (menu->target == ContextMenuTarget::desktop)
        return first ? ContextMenuAction::open_start : ContextMenuAction::refresh_desktop;
    return first ? ContextMenuAction::restore_maximize : ContextMenuAction::close_window;
}

void context_menu_draw(const ContextMenu *menu, void *context, ContextMenuFillRect fill_rect,
                       ContextMenuDrawText draw_text) {
    if (!menu || !menu->open || !fill_rect || !draw_text)
        return;
    const graphics_rect_t bounds = menu->bounds;
    // Keep geometry, palette, and labels in the control; the shell supplies only draw primitives.
    fill_rect(context, bounds, 0xf0f4f8);
    fill_rect(context, {bounds.x, bounds.y, bounds.width, 1}, 0x7893aa);
    const char *first =
        menu->target == ContextMenuTarget::desktop ? "Open Start menu" : "Restore / Maximize";
    const char *second =
        menu->target == ContextMenuTarget::desktop ? "Refresh desktop" : "Close window";
    draw_text(context, bounds.x + 12, bounds.y + 10, first, 0x17283a, 0xf0f4f8);
    draw_text(context, bounds.x + 12, bounds.y + 38, second, 0x17283a, 0xf0f4f8);
}
} // namespace desktopos::gui
