#include "../gui/desktop_shell.h"
#include <cassert>
#include <cstring>

namespace {
graphics_surface_t framebuffer{};
uint64_t presents;
uint64_t dirty_resets;
int blur_calls;
int window_draws;
int last_window = -1;
graphics_rect_t restored[64];
size_t restore_count;
uint8_t texture_pixel[4]{};

void record_restore(void *, graphics_surface_t *, graphics_rect_t bounds) {
    assert(restore_count < sizeof(restored) / sizeof(restored[0]));
    restored[restore_count++] = bounds;
}
void record_window(void *, desktopos::gui::Window &, int index) {
    window_draws++;
    last_window = index;
}
void record_blur(void *, graphics_surface_t *, int width, int y) {
    assert(width == 1024);
    assert(y == 716);
    blur_calls++;
}
bool restored_rect(int x, int y, int width, int height) {
    for (size_t i = 0; i < restore_count; i++)
        if (restored[i].x == x && restored[i].y == y && restored[i].width == width &&
            restored[i].height == height)
            return true;
    return false;
}
} // namespace

extern "C" uint64_t graphics_width(void) { return 1024; }
extern "C" uint64_t graphics_height(void) { return 768; }
extern "C" graphics_surface_t *graphics_framebuffer_surface(void) { return &framebuffer; }
extern "C" void graphics_dirty_reset(uint32_t, uint32_t) { dirty_resets++; }
extern "C" void graphics_present(void) { presents++; }
extern "C" void graphics_surface_fill_rounded(graphics_surface_t *, graphics_rect_t, uint32_t,
                                              uint32_t) {}
extern "C" void graphics_surface_gradient(graphics_surface_t *, graphics_rect_t, uint32_t,
                                          uint32_t) {}
extern "C" void graphics_draw_texture(const graphics_texture_t *, graphics_rect_t) {}
extern "C" void draw_rect(int, int, int, int, uint32_t) {}
extern "C" void draw_line(int, int, int, int, uint32_t) {}
extern "C" void draw_string(int, int, const char *, uint32_t, uint32_t) {}
extern "C" void draw_string_transparent(int, int, const char *, uint32_t) {}
extern "C" bool clock_read_local(kernel_datetime_t *) { return false; }

int main() {
    using namespace desktopos::gui;
    app_registry_t apps{};
    apps.count = 1;
    std::strcpy(apps.entries[0].id, "about");
    std::strcpy(apps.entries[0].name, "About DesktopOS");
    WindowManager manager{};
    window_manager_init(&manager);
    const int slot = window_manager_open(&manager, 0, "about", 1024, 768, 52);
    assert(slot == 0);
    graphics_texture_t icons[1] = {{texture_pixel, 1, 1, sizeof(texture_pixel)}};
    graphics_texture_t taskbar{texture_pixel, 1, 1, sizeof(texture_pixel)};
    graphics_texture_t cursor{};
    StartMenu start{};
    start_menu_init(&start);
    ContextMenu context{};
    context_menu_init(&context);
    TaskbarClock clock{};
    DesktopShellSceneState state{};
    DesktopShellScene scene{
        &state,  &apps,          &manager,      icons,      1,   &taskbar, &cursor,
        &start,  &context,       &clock,        120,        100, 52,       false,
        nullptr, record_restore, record_window, record_blur};

    assert(!desktop_shell_render(nullptr, false));
    assert(desktop_shell_render(&scene, false));
    assert(state.initial_scene && !state.redraw_windows);
    assert(state.previous_window_count == 1);
    assert(window_draws == 1 && last_window == 0);
    assert(presents == 1 && dirty_resets == 1 && blur_calls == 1);
    assert(restored_rect(0, 0, 1024, 768));

    restore_count = 0;
    assert(!desktop_shell_render(&scene, false));
    assert(window_draws == 1 && presents == 2 && blur_calls == 2);

    scene.pointer_x++;
    restore_count = 0;
    assert(!desktop_shell_render(&scene, false));
    assert(window_draws == 2);
    assert(restored_rect(284, 202, 456, 318));
    assert(restored_rect(120, 100, 24, 24));
    assert(restored_rect(121, 100, 24, 24));
    assert(state.previous_pointer.x == 121 && state.previous_pointer.y == 100);

    start_menu_open(&start);
    restore_count = 0;
    assert(!desktop_shell_render(&scene, false));
    assert(state.previous_start);
    start_menu_close(&start);
    restore_count = 0;
    assert(!desktop_shell_render(&scene, false));
    assert(!state.previous_start);
    assert(restored_rect(8, 386, 368, 326));
    assert(presents == 5);
    return 0;
}
