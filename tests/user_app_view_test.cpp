#include "user_app_view.h"
#include <cassert>
#include <cstring>
#include <kernel/graphics.h>

static graphics_surface_t surface{};
static graphics_rect_t requested_clip{};
static graphics_rect_t first_clip{};
static int clip_calls;
static graphics_rect_t last_rect{};
static int rect_calls;
static int text_calls;
static char last_text[DESKTOPOS_GUI_TEXT_BYTES];

extern "C" graphics_surface_t *graphics_framebuffer_surface(void) { return &surface; }
extern "C" void graphics_surface_set_clip(graphics_surface_t *target, graphics_rect_t clip) {
    target->clip = clip;
    if (target->width && target->height) {
        if (clip.x < 0)
            clip.x = 0;
        if (clip.y < 0)
            clip.y = 0;
        if (clip.x + clip.width > static_cast<int>(target->width))
            clip.width = static_cast<int>(target->width) - clip.x;
        if (clip.y + clip.height > static_cast<int>(target->height))
            clip.height = static_cast<int>(target->height) - clip.y;
    }
    target->clip = clip;
    clip_calls++;
    if (clip_calls == 1)
        first_clip = clip;
    requested_clip = target->clip;
}
extern "C" void draw_rect(int x, int y, int width, int height, uint32_t) {
    last_rect = {x, y, width, height};
    rect_calls++;
}
extern "C" void draw_string_transparent(int x, int y, const char *text, uint32_t) {
    (void)x;
    (void)y;
    std::strncpy(last_text, text, sizeof(last_text) - 1);
    text_calls++;
}

int main() {
    using namespace desktopos::gui;
    surface.clip = {1, 2, 300, 200};
    const graphics_rect_t original_clip = surface.clip;
    desktopos_gui_command_t commands[3] = {
        {},
        {},
        {},
    };
    commands[0].type = DESKTOPOS_GUI_FILL_RECT;
    commands[0].x = 3;
    commands[0].y = 4;
    commands[0].width = 25;
    commands[0].height = 12;
    commands[1].type = DESKTOPOS_GUI_DRAW_TEXT;
    commands[1].x = 5;
    commands[1].y = 22;
    std::strcpy(commands[1].text, "user frame");
    commands[2].type = 99;
    gui_app_view view{};
    view.x = 40;
    view.y = 50;
    view.width = 320;
    view.height = 240;
    surface.width = 640;
    surface.height = 480;
    clip_calls = 0;
    view.user_commands = commands;
    view.user_command_count = 3;
    assert(gui_draw_user_app_frame(&view));
    assert(rect_calls == 1 && text_calls == 1);
    assert(last_rect.x == 53 && last_rect.y == 98 && last_rect.width == 25 &&
           last_rect.height == 12);
    assert(std::strcmp(last_text, "user frame") == 0);
    assert(first_clip.x == 50 && first_clip.y == 94 && first_clip.width == 300 &&
           first_clip.height == 186);
    assert(requested_clip.x == original_clip.x && requested_clip.y == original_clip.y &&
           requested_clip.width == original_clip.width &&
           requested_clip.height == original_clip.height);
    assert(surface.clip.x == original_clip.x && surface.clip.y == original_clip.y &&
           surface.clip.width == original_clip.width &&
           surface.clip.height == original_clip.height);
    view.user_command_count = 0;
    assert(!gui_draw_user_app_frame(&view));
}
