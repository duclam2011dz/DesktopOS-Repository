#include "../gui/taskbar.h"
#include <cassert>

namespace {
int fill_calls;
graphics_rect_t fills[8];
int texture_calls;
graphics_rect_t textures[8];
int start_clicks;
int activate_clicks;
int activated_slot = -1;
} // namespace

extern "C" void graphics_surface_fill_rounded(graphics_surface_t *, graphics_rect_t bounds,
                                              uint32_t, uint32_t) {
    fills[fill_calls++] = bounds;
}
extern "C" void graphics_draw_texture(const graphics_texture_t *, graphics_rect_t bounds) {
    textures[texture_calls++] = bounds;
}

static void capture_start(void *) { start_clicks++; }
static void capture_activate(void *, int slot) {
    activate_clicks++;
    activated_slot = slot;
}

int main() {
    using desktopos::gui::TaskbarActionKind;
    auto hit = desktopos::gui::taskbar_hit_test;
    assert(hit(0, 716, 768, 52, 3).kind == TaskbarActionKind::open_start);
    assert(hit(59, 767, 768, 52, 3).kind == TaskbarActionKind::open_start);
    assert(hit(60, 716, 768, 52, 3).kind == TaskbarActionKind::none);
    assert(hit(141, 716, 768, 52, 3).kind == TaskbarActionKind::none);
    assert(hit(142, 716, 768, 52, 3).index == 0);
    assert(hit(184, 767, 768, 52, 3).index == 0);
    assert(hit(185, 716, 768, 52, 3).index == 1);
    assert(hit(270, 716, 768, 52, 3).index == 2);
    assert(hit(271, 716, 768, 52, 3).kind == TaskbarActionKind::none);
    assert(hit(142, 715, 768, 52, 3).kind == TaskbarActionKind::none);
    assert(hit(142, 768, 768, 52, 3).kind == TaskbarActionKind::none);
    assert(hit(-1, 716, 768, 52, 3).kind == TaskbarActionKind::none);
    assert(hit(142, 716, 768, 52, -1).kind == TaskbarActionKind::none);
    assert(hit(142, 716, 768, 52, 0).kind == TaskbarActionKind::none);
    desktopos::gui::WindowManager manager{};
    manager.count = 3;
    manager.focused = 1;
    manager.order[0] = 0;
    manager.order[1] = 1;
    manager.order[2] = 2;
    manager.windows[0] = {0, 0, 0, 100, 80, 0, 0, 100, 80, true, false, false};
    manager.windows[1] = {1, 0, 0, 100, 80, 0, 0, 100, 80, true, true, false};
    manager.windows[2] = {2, 0, 0, 100, 80, 0, 0, 100, 80, false, false, false};
    graphics_texture_t icons[2]{};
    icons[0].pixels = reinterpret_cast<const uint8_t *>(1);
    icons[1].pixels = reinterpret_cast<const uint8_t *>(1);
    graphics_surface_t canvas{};
    desktopos::gui::taskbar_draw_windows(&canvas, &manager, icons, 2, 716);
    assert(fill_calls == 4 && texture_calls == 2);
    assert(fills[0].x == 142 && fills[0].y == 722);
    assert(fills[2].x == 185 && fills[2].y == 722);
    assert(textures[0].x == 147 && textures[0].y == 725);
    assert(textures[1].x == 190 && textures[1].y == 725);
    assert(fills[3].x == 190 && fills[3].y == 755);
    const desktopos::gui::TaskbarClickHandlers handlers = {nullptr, capture_start,
                                                           capture_activate};
    assert(desktopos::gui::taskbar_dispatch_click(0, 716, 768, 52, &manager, &handlers));
    assert(start_clicks == 1);
    assert(desktopos::gui::taskbar_dispatch_click(142, 716, 768, 52, &manager, &handlers));
    assert(activate_clicks == 1 && activated_slot == 0);
    assert(desktopos::gui::taskbar_dispatch_click(185, 716, 768, 52, &manager, &handlers));
    assert(activate_clicks == 2 && activated_slot == 1);
    assert(!desktopos::gui::taskbar_dispatch_click(228, 716, 768, 52, &manager, &handlers));
    assert(!desktopos::gui::taskbar_dispatch_click(271, 716, 768, 52, &manager, &handlers));
    manager.order[0] = desktopos::gui::max_windows;
    assert(!desktopos::gui::taskbar_dispatch_click(142, 716, 768, 52, &manager, &handlers));
    assert(!desktopos::gui::taskbar_dispatch_click(0, 716, 768, 52, &manager, nullptr));
    return 0;
}
