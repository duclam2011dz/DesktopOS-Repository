#ifndef DESKTOPOS_GUI_START_MENU_H
#define DESKTOPOS_GUI_START_MENU_H

extern "C" {
#include <kernel/apps.h>
#include <kernel/graphics.h>
}

namespace desktopos::gui {
using StartMenuOpenApp = void (*)(void *context, const app_manifest_entry_t *entry);

struct StartMenu {
    bool open;
};

void start_menu_init(StartMenu *menu);
void start_menu_open(StartMenu *menu);
void start_menu_close(StartMenu *menu);
void start_menu_toggle(StartMenu *menu);
bool start_menu_is_open(const StartMenu *menu);
graphics_rect_t start_menu_bounds(int screen_height, int taskbar_height);
bool start_menu_contains(graphics_rect_t bounds, int x, int y);
int start_menu_app_at(const StartMenu *menu, graphics_rect_t bounds, int x, int y,
                      size_t app_count);
int start_menu_shortcut_at(const StartMenu *menu, graphics_rect_t bounds, int x, int y,
                           const app_registry_t *registry);
bool start_menu_activate(StartMenu *menu, graphics_rect_t bounds, int x, int y,
                         const app_registry_t *registry, StartMenuOpenApp open_app, void *context);
void start_menu_draw(graphics_surface_t *canvas, const app_registry_t *registry,
                     const graphics_texture_t *icons, int screen_height, int taskbar_height);
} // namespace desktopos::gui

#endif
