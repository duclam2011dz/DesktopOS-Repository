#include "list.h"
extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
namespace {
bool contains(const graphics_rect_t &bounds, int x, int y) {
    return bounds.width > 0 && bounds.height > 0 && x >= bounds.x && y >= bounds.y &&
           (int64_t)x < (int64_t)bounds.x + bounds.width &&
           (int64_t)y < (int64_t)bounds.y + bounds.height;
}

size_t visible_rows(const ListWidget *list) {
    if (!list || list->row_height <= 0 || list->bounds.height <= 0)
        return 0;
    return (size_t)(list->bounds.height / list->row_height);
}

void clamp_view(ListWidget *list) {
    if (!list)
        return;
    size_t rows = visible_rows(list);
    size_t max_first = list->item_count > rows ? list->item_count - rows : 0;
    if (list->first_visible > max_first)
        list->first_visible = max_first;
    if (list->selected >= list->item_count)
        list->selected = SIZE_MAX;
}
} // namespace

void list_widget_init(ListWidget *list, const char *id, graphics_rect_t bounds, int row_height) {
    if (!list)
        return;
    *list = {};
    list->id = id;
    list->bounds = bounds;
    list->row_height = row_height;
    list->selected = SIZE_MAX;
    list->enabled = true;
}

void list_widget_set_bounds(ListWidget *list, graphics_rect_t bounds) {
    if (!list)
        return;
    list->bounds = bounds;
    clamp_view(list);
}

bool list_widget_set_items(ListWidget *list, const char *const *items, size_t count) {
    if (!list || (!items && count) || count > list_widget_max_items)
        return false;
    for (size_t i = 0; i < count; i++)
        if (!items[i])
            return false;
    for (size_t i = 0; i < count; i++)
        list->items[i] = items[i];
    list->item_count = count;
    list->selected = SIZE_MAX;
    list->first_visible = 0;
    clamp_view(list);
    return true;
}

size_t list_widget_hit_row(const ListWidget *list, int x, int y) {
    if (!list || !list->enabled || !contains(list->bounds, x, y) || list->row_height <= 0)
        return SIZE_MAX;
    size_t row = (size_t)((y - list->bounds.y) / list->row_height);
    size_t index = list->first_visible + row;
    return index < list->item_count && row < visible_rows(list) ? index : SIZE_MAX;
}

bool list_widget_select_at(ListWidget *list, int x, int y) {
    size_t index = list_widget_hit_row(list, x, y);
    return index != SIZE_MAX && list_widget_select(list, index);
}

bool list_widget_select(ListWidget *list, size_t index) {
    if (!list || !list->enabled || index >= list->item_count)
        return false;
    size_t rows = visible_rows(list);
    if (rows && index < list->first_visible)
        list->first_visible = index;
    else if (rows && index >= list->first_visible + rows)
        list->first_visible = index - rows + 1;
    list->selected = index;
    return true;
}

bool list_widget_scroll(ListWidget *list, int rows) {
    if (!list || !list->enabled || !rows)
        return false;
    size_t old = list->first_visible;
    size_t count = list->item_count;
    size_t visible = visible_rows(list);
    size_t max_first = count > visible ? count - visible : 0;
    if (rows < 0) {
        size_t amount = (size_t)(-(rows + 1)) + 1;
        list->first_visible = amount > old ? 0 : old - amount;
    } else {
        size_t amount = (size_t)rows;
        list->first_visible =
            amount > max_first - (old < max_first ? old : max_first) ? max_first : old + amount;
    }
    return old != list->first_visible;
}

void list_widget_draw(const ListWidget *list, uint32_t foreground, uint32_t selection_color) {
    if (!list || !list->enabled)
        return;
    size_t rows = visible_rows(list);
    for (size_t row = 0; row < rows && list->first_visible + row < list->item_count; row++) {
        size_t index = list->first_visible + row;
        int y = list->bounds.y + (int)row * list->row_height;
        if (index == list->selected)
            draw_rect(list->bounds.x, y, list->bounds.width, list->row_height, selection_color);
        draw_string_transparent(list->bounds.x + 4, y, list->items[index], foreground);
    }
}
} // namespace desktopos::gui
