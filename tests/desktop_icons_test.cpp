#include "../gui/desktop_icons.h"
#include <cassert>
#include <cstring>

namespace {
graphics_surface_t surface{};
int restore_calls;
graphics_rect_t restored[APP_MANIFEST_MAX_APPS];
int rect_calls;
graphics_rect_t rectangles[APP_MANIFEST_MAX_APPS];
int rounded_calls;
int text_calls;
} // namespace

extern "C" graphics_surface_t *graphics_framebuffer_surface(void) { return &surface; }
extern "C" void graphics_draw_texture(const graphics_texture_t *, graphics_rect_t bounds) {
    rectangles[rect_calls++] = bounds;
}
extern "C" void draw_rect(int x, int y, int width, int height, uint32_t) {
    rectangles[rect_calls++] = {x, y, width, height};
}
extern "C" void graphics_surface_fill_rounded(graphics_surface_t *, graphics_rect_t, uint32_t,
                                              uint32_t) {
    rounded_calls++;
}
extern "C" void draw_string_transparent(int, int, const char *, uint32_t) { text_calls++; }

static void capture_restore(void *, graphics_rect_t bounds) { restored[restore_calls++] = bounds; }

int main() {
    using namespace desktopos::gui;
    const graphics_rect_t explorer = desktop_icon_footprint("File Explorer", 24, 24);
    assert(explorer.x == 2 && explorer.y == 24 && explorer.width == 116 && explorer.height == 70);
    const graphics_rect_t terminal = desktop_icon_footprint("Terminal", 24, 118);
    assert(terminal.x == 10 && terminal.y == 118 && terminal.width == 76 && terminal.height == 70);

    app_registry_t registry{};
    registry.count = 2;
    std::strcpy(registry.entries[0].name, "File Explorer");
    std::strcpy(registry.entries[1].name, "Terminal");
    desktop_icons_restore(&registry, capture_restore, nullptr);
    assert(restore_calls == 2);
    assert(restored[0].x == explorer.x && restored[0].y == explorer.y);
    assert(restored[1].x == terminal.x && restored[1].y == terminal.y);
    desktop_icons_restore(&registry, nullptr, nullptr);
    desktop_icons_restore(nullptr, capture_restore, nullptr);
    assert(restore_calls == 2);

    graphics_texture_t icons[2]{};
    desktop_icons_draw(&registry, icons, 2);
    assert(rect_calls == 2 && rounded_calls == 2 && text_calls == 2);
    assert(rectangles[0].x == 24 && rectangles[0].y == 24);
    assert(rectangles[1].x == 24 && rectangles[1].y == 118);
    rect_calls = rounded_calls = text_calls = 0;
    desktop_icons_draw(&registry, icons, 1);
    assert(rect_calls == 1 && rounded_calls == 1 && text_calls == 1);
    return 0;
}
