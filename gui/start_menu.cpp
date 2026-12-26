#include "start_menu.h"
extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
namespace {
constexpr int menu_x = 12;
constexpr int menu_width = 360;
constexpr int menu_height = 318;
constexpr int menu_gap = 8;
constexpr uint32_t ink = 0x14263d;
constexpr uint32_t white = 0xf7fbff;

bool contains(const graphics_rect_t &bounds, int x, int y) {
    return x >= bounds.x && y >= bounds.y && (int64_t)x < (int64_t)bounds.x + bounds.width &&
           (int64_t)y < (int64_t)bounds.y + bounds.height;
}

bool same_id(const char *left, const char *right) {
    if (!left || !right)
        return false;
    for (size_t i = 0; i < sizeof(app_manifest_entry_t::id); i++) {
        if (left[i] != right[i])
            return false;
        if (!left[i])
            return true;
    }
    return false;
}
} // namespace

void start_menu_init(StartMenu *menu) {
    if (menu)
        menu->open = false;
}

void start_menu_open(StartMenu *menu) {
    if (menu)
        menu->open = true;
}

void start_menu_close(StartMenu *menu) {
    if (menu)
        menu->open = false;
}

void start_menu_toggle(StartMenu *menu) {
    if (menu)
        menu->open = !menu->open;
}

bool start_menu_is_open(const StartMenu *menu) { return menu && menu->open; }

graphics_rect_t start_menu_bounds(int screen_height, int taskbar_height) {
    return {menu_x, screen_height - taskbar_height - menu_height - menu_gap, menu_width,
            menu_height};
}

bool start_menu_contains(graphics_rect_t bounds, int x, int y) { return contains(bounds, x, y); }

int start_menu_app_at(const StartMenu *menu, graphics_rect_t bounds, int x, int y,
                      size_t app_count) {
    if (!start_menu_is_open(menu) || !start_menu_contains(bounds, x, y) || x >= bounds.x + 220 ||
        y < bounds.y + 55)
        return -1;
    size_t index = (size_t)((y - (bounds.y + 55)) / 39);
    return index < app_count ? (int)index : -1;
}

int start_menu_shortcut_at(const StartMenu *menu, graphics_rect_t bounds, int x, int y,
                           const app_registry_t *registry) {
    if (!start_menu_is_open(menu) || !registry || !start_menu_contains(bounds, x, y) ||
        x < bounds.x + 226 || x >= bounds.x + 352 || y < bounds.y + 48 || y >= bounds.y + 264)
        return -1;
    size_t index = (size_t)((y - (bounds.y + 48)) / 36);
    return index < registry->start_item_count ? (int)index : -1;
}

bool start_menu_activate(StartMenu *menu, graphics_rect_t bounds, int x, int y,
                         const app_registry_t *registry, StartMenuOpenApp open_app, void *context) {
    if (!menu || !start_menu_is_open(menu) || !registry || !open_app)
        return false;
    const app_manifest_entry_t *entry = nullptr;
    const size_t app_count =
        registry->count < APP_MANIFEST_MAX_APPS ? registry->count : (size_t)APP_MANIFEST_MAX_APPS;
    int app = start_menu_app_at(menu, bounds, x, y, app_count);
    if (app >= 0 && app < APP_MANIFEST_MAX_APPS) {
        entry = &registry->entries[app];
    } else {
        int shortcut = start_menu_shortcut_at(menu, bounds, x, y, registry);
        if (shortcut >= 0 && (size_t)shortcut < APP_MANIFEST_MAX_START_ITEMS) {
            const char *target = registry->start_items[shortcut].app_id;
            for (size_t i = 0; i < registry->count && i < APP_MANIFEST_MAX_APPS; i++) {
                if (same_id(registry->entries[i].id, target)) {
                    entry = &registry->entries[i];
                    break;
                }
            }
        }
    }
    if (!entry || !entry->id[0])
        return false;
    open_app(context, entry);
    start_menu_close(menu);
    return true;
}

void start_menu_draw(graphics_surface_t *canvas, const app_registry_t *registry,
                     const graphics_texture_t *icons, int screen_height, int taskbar_height) {
    if (!canvas || !registry)
        return;
    graphics_rect_t bounds = start_menu_bounds(screen_height, taskbar_height);
    int x = bounds.x, y = bounds.y;
    graphics_surface_fill_rounded(canvas, {x - 4, y - 4, menu_width + 8, menu_height + 8}, 12,
                                  0x020a164c);
    graphics_surface_fill_rounded(canvas, bounds, 9, 0xeaf4fcf5);
    graphics_surface_gradient(canvas, {x + 2, y + 2, menu_width - 4, 44}, 0xbce4f8f2, 0x699bc4e8);
    graphics_surface_fill_rounded(canvas, {x + 12, y + 9, 28, 28}, 14, 0x246dbbff);
    draw_rect(x + 19, y + 16, 6, 6, 0xffffff);
    draw_rect(x + 27, y + 16, 6, 6, 0xd5efff);
    draw_rect(x + 19, y + 24, 6, 6, 0xb8e0ff);
    draw_rect(x + 27, y + 24, 6, 6, 0xf4fbff);
    draw_string_transparent(x + 50, y + 15, "DESKTOPOS PROGRAMS", ink);
    graphics_surface_fill_rounded(canvas, {x + 226, y + 48, 126, 216}, 5, 0x7badd0a4);
    draw_rect(x + 220, y + 48, 1, 216, 0xa5bdcf);
    size_t app_count = registry->count < (size_t)APP_MANIFEST_MAX_APPS
                           ? registry->count
                           : (size_t)APP_MANIFEST_MAX_APPS;
    for (size_t i = 0; i < app_count; i++) {
        int row_y = y + 55 + (int)i * 39;
        if (icons && icons[i].pixels)
            graphics_draw_texture(&icons[i], {x + 18, row_y, 27, 27});
        draw_string_transparent(x + 54, row_y + 6, registry->entries[i].name, ink);
    }
    size_t shortcut_count = registry->start_item_count < (size_t)APP_MANIFEST_MAX_START_ITEMS
                                ? registry->start_item_count
                                : (size_t)APP_MANIFEST_MAX_START_ITEMS;
    for (size_t i = 0; i < shortcut_count; i++)
        draw_string_transparent(x + 242, y + 62 + (int)i * 36, registry->start_items[i].label, ink);
    graphics_surface_gradient(canvas, {x + 2, y + menu_height - 40, menu_width - 4, 38}, 0x7597b7d8,
                              0x3d6286e8);
    draw_string_transparent(x + 238, y + menu_height - 26, "SHUT DOWN", white);
}
} // namespace desktopos::gui
