#include "desktop_icons.h"
extern "C" {
#include <kernel/string.h>
}

namespace desktopos::gui {
namespace {
constexpr uint32_t label_foreground = 0xf7fbff;
constexpr uint32_t label_background = 0x092c4eaa;
constexpr uint32_t fallback_icon = 0x368dd2;
constexpr int icon_x = 24;
constexpr int first_icon_y = 24;
constexpr int icon_step = 94;
} // namespace

graphics_rect_t desktop_icon_footprint(const char *name, int x, int y) {
    const int label_width = (int)strlen(name ? name : "") * 8 + 12;
    int label_x = x + 24 - label_width / 2;
    if (label_x < 2)
        label_x = 2;
    const int left = label_x < x ? label_x : x;
    const int label_right = label_x + label_width;
    const int icon_right = x + 48;
    const int right = label_right > icon_right ? label_right : icon_right;
    return {left, y, right - left, 70};
}

void desktop_icons_restore(const app_registry_t *registry, DesktopIconRestore restore,
                           void *context) {
    if (!registry || !restore)
        return;
    size_t count = registry->count;
    if (count > APP_MANIFEST_MAX_APPS)
        count = APP_MANIFEST_MAX_APPS;
    for (size_t i = 0; i < count; i++)
        restore(context, desktop_icon_footprint(registry->entries[i].name, icon_x,
                                                first_icon_y + (int)i * icon_step));
}

void desktop_icons_draw(const app_registry_t *registry, const graphics_texture_t *icons,
                        size_t icon_capacity) {
    if (!registry || !icons)
        return;
    graphics_surface_t *canvas = graphics_framebuffer_surface();
    if (!canvas)
        return;
    size_t count = registry->count;
    if (count > APP_MANIFEST_MAX_APPS)
        count = APP_MANIFEST_MAX_APPS;
    if (count > icon_capacity)
        count = icon_capacity;
    for (size_t i = 0; i < count; i++) {
        const int y = first_icon_y + (int)i * icon_step;
        if (icons[i].pixels)
            graphics_draw_texture(&icons[i], {icon_x, y, 48, 48});
        else
            draw_rect(icon_x, y, 48, 48, fallback_icon);
        const int label_width = (int)strlen(registry->entries[i].name) * 8 + 12;
        int label_x = icon_x + 24 - label_width / 2;
        if (label_x < 2)
            label_x = 2;
        graphics_surface_fill_rounded(canvas, {label_x, y + 51, label_width, 19}, 5,
                                      label_background);
        draw_string_transparent(label_x + 6, y + 53, registry->entries[i].name, label_foreground);
    }
}
} // namespace desktopos::gui
