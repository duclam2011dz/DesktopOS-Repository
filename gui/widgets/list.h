#ifndef DESKTOPOS_GUI_LIST_WIDGET_H
#define DESKTOPOS_GUI_LIST_WIDGET_H

#include "button.h"

namespace desktopos::gui {
constexpr size_t list_widget_max_items = 32;

struct ListWidget {
    const char *id;
    graphics_rect_t bounds;
    const char *items[list_widget_max_items];
    size_t item_count;
    size_t selected;
    size_t first_visible;
    int row_height;
    bool enabled;
};

void list_widget_init(ListWidget *list, const char *id, graphics_rect_t bounds, int row_height);
void list_widget_set_bounds(ListWidget *list, graphics_rect_t bounds);
bool list_widget_set_items(ListWidget *list, const char *const *items, size_t count);
size_t list_widget_hit_row(const ListWidget *list, int x, int y);
bool list_widget_select_at(ListWidget *list, int x, int y);
bool list_widget_select(ListWidget *list, size_t index);
bool list_widget_scroll(ListWidget *list, int rows);
void list_widget_draw(const ListWidget *list, uint32_t foreground, uint32_t selection_color);
} // namespace desktopos::gui

#endif
