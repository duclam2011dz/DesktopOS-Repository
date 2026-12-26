#include "../gui/widgets/list.h"
#include <cassert>
#include <climits>
#include <string_view>

namespace {
int text_draw_count;
int selection_draw_count;
int selection_y;
std::string_view first_drawn_text;
} // namespace

extern "C" void draw_rect(int, int y, int, int, uint32_t) {
    selection_draw_count++;
    selection_y = y;
}

extern "C" void draw_string_transparent(int, int, const char *text, uint32_t) {
    if (!text_draw_count)
        first_drawn_text = text;
    text_draw_count++;
}

int main() {
    using namespace desktopos::gui;
    ListWidget list{};
    list_widget_init(&list, "files", {10, 20, 100, 40}, 20);
    const char *items[] = {"zero", "one", "two", "three"};
    assert(list_widget_set_items(&list, items, 4));
    assert(list.item_count == 4);
    assert(list_widget_hit_row(&list, 10, 20) == 0);
    assert(list_widget_hit_row(&list, 109, 39) == 0);
    assert(list_widget_hit_row(&list, 10, 40) == 1);
    assert(list_widget_hit_row(&list, 110, 40) == SIZE_MAX);
    assert(list_widget_hit_row(&list, 10, 60) == SIZE_MAX);
    assert(list_widget_select_at(&list, 15, 41));
    assert(list.selected == 1);
    list_widget_draw(&list, 0x14263d, 0x8ebbe0);
    assert(text_draw_count == 2);
    assert(first_drawn_text == "zero");
    assert(selection_draw_count == 1);
    assert(selection_y == 40);
    assert(list_widget_scroll(&list, 1));
    assert(list.first_visible == 1);
    assert(list_widget_hit_row(&list, 15, 20) == 1);
    assert(list_widget_select(&list, 3));
    assert(list.first_visible == 2);
    assert(list_widget_hit_row(&list, 15, 20) == 2);
    assert(!list_widget_scroll(&list, 1));
    assert(list_widget_scroll(&list, INT_MIN));
    assert(list.first_visible == 0);
    list.enabled = false;
    assert(list_widget_hit_row(&list, 15, 25) == SIZE_MAX);
    assert(!list_widget_select(&list, 0));
    assert(!list_widget_set_items(&list, items, list_widget_max_items + 1));
    const char *invalid[] = {nullptr};
    assert(!list_widget_set_items(&list, invalid, 1));
    list_widget_set_bounds(&list, {0, 0, 10, 0});
    assert(list_widget_hit_row(&list, 0, 0) == SIZE_MAX);
    return 0;
}
