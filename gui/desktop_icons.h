#ifndef DESKTOPOS_GUI_DESKTOP_ICONS_H
#define DESKTOPOS_GUI_DESKTOP_ICONS_H

extern "C" {
#include <kernel/apps.h>
#include <kernel/graphics.h>
}

namespace desktopos::gui {
using DesktopIconRestore = void (*)(void *context, graphics_rect_t bounds);

graphics_rect_t desktop_icon_footprint(const char *name, int x, int y);
void desktop_icons_restore(const app_registry_t *registry, DesktopIconRestore restore,
                           void *context);
void desktop_icons_draw(const app_registry_t *registry, const graphics_texture_t *icons,
                        size_t icon_capacity);
} // namespace desktopos::gui

#endif
