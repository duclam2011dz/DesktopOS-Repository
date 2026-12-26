#include "../gui/start_menu.h"
#include <cassert>
#include <cstring>

namespace {
int open_calls;
char opened_id[32];
void capture_open(void *, const app_manifest_entry_t *entry) {
    open_calls++;
    std::strncpy(opened_id, entry->id, sizeof(opened_id) - 1);
    opened_id[sizeof(opened_id) - 1] = 0;
}
} // namespace

int main() {
    using namespace desktopos::gui;
    StartMenu menu{};
    start_menu_init(&menu);
    assert(!start_menu_is_open(&menu));
    graphics_rect_t bounds = start_menu_bounds(768, 52);
    assert(bounds.x == 12 && bounds.y == 390 && bounds.width == 360 && bounds.height == 318);
    assert(start_menu_contains(bounds, 12, 390));
    assert(!start_menu_contains(bounds, 372, 500));
    assert(start_menu_app_at(&menu, bounds, 20, bounds.y + 55, 5) == -1);
    start_menu_open(&menu);
    assert(start_menu_app_at(&menu, bounds, 20, bounds.y + 55, 2) == 0);
    assert(start_menu_app_at(&menu, bounds, 231, bounds.y + 94, 2) == 1);
    assert(start_menu_app_at(&menu, bounds, 232, bounds.y + 55, 2) == -1);
    assert(start_menu_app_at(&menu, bounds, 20, bounds.y + 133, 2) == -1);
    assert(start_menu_app_at(&menu, bounds, 11, bounds.y + 55, 2) == -1);

    app_registry_t registry{};
    registry.count = 2;
    std::strcpy(registry.entries[0].id, "explorer");
    std::strcpy(registry.entries[1].id, "terminal");
    registry.start_item_count = APP_MANIFEST_MAX_START_ITEMS;
    std::strcpy(registry.start_items[0].app_id, "terminal");
    assert(start_menu_shortcut_at(&menu, bounds, bounds.x + 226, bounds.y + 48, &registry) == 0);
    assert(start_menu_shortcut_at(&menu, bounds, bounds.x + 250, bounds.y + 84, &registry) == 1);
    assert(start_menu_shortcut_at(&menu, bounds, bounds.x + 250, bounds.y + 156, &registry) == 3);
    assert(start_menu_shortcut_at(&menu, bounds, bounds.x + 250, bounds.y + 192, &registry) == -1);
    assert(start_menu_shortcut_at(&menu, bounds, bounds.x + 352, bounds.y + 48, &registry) == -1);
    assert(start_menu_shortcut_at(&menu, bounds, bounds.x + 250, bounds.y + 48, nullptr) == -1);
    assert(start_menu_activate(&menu, bounds, 20, bounds.y + 55, &registry, capture_open, nullptr));
    assert(open_calls == 1 && std::strcmp(opened_id, "explorer") == 0);
    assert(!start_menu_is_open(&menu));
    start_menu_open(&menu);
    assert(start_menu_activate(&menu, bounds, bounds.x + 230, bounds.y + 48, &registry,
                               capture_open, nullptr));
    assert(open_calls == 2 && std::strcmp(opened_id, "terminal") == 0);
    assert(!start_menu_is_open(&menu));
    start_menu_open(&menu);
    assert(!start_menu_activate(&menu, bounds, bounds.x + 230, bounds.y + 84, &registry,
                                capture_open, nullptr));
    assert(open_calls == 2 && start_menu_is_open(&menu));
    start_menu_toggle(&menu);
    assert(!start_menu_is_open(&menu));
    start_menu_toggle(&menu);
    assert(start_menu_is_open(&menu));
    start_menu_close(&menu);
    assert(!start_menu_is_open(&menu));
    start_menu_open(nullptr);
    start_menu_toggle(nullptr);
    start_menu_close(nullptr);
    assert(!start_menu_is_open(nullptr));
    return 0;
}
