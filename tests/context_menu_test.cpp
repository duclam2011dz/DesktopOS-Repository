#include "../gui/controls/context_menu.h"
#include <cassert>
#include <cstring>

using namespace desktopos::gui;

struct DrawCapture {
    int rectangles = 0;
    int texts = 0;
    const char *first_text = nullptr;
    const char *second_text = nullptr;
};

static void capture_rect(void *opaque, graphics_rect_t, uint32_t) {
    static_cast<DrawCapture *>(opaque)->rectangles++;
}

static void capture_text(void *opaque, int, int, const char *text, uint32_t, uint32_t) {
    auto *capture = static_cast<DrawCapture *>(opaque);
    if (capture->texts == 0)
        capture->first_text = text;
    else if (capture->texts == 1)
        capture->second_text = text;
    capture->texts++;
}

int main() {
    ContextMenu menu{};
    context_menu_init(&menu);
    assert(!context_menu_is_open(&menu));
    assert(context_menu_bounds(&menu).width == 0);
    assert(!context_menu_open(nullptr, ContextMenuTarget::desktop, -1, 0, 0, 1024, 768, 52));
    assert(!context_menu_open(&menu, ContextMenuTarget::window, -1, 0, 0, 1024, 768, 52));
    assert(!context_menu_open(&menu, ContextMenuTarget::desktop, -1, 0, 0, 0, 768, 52));

    assert(context_menu_open(&menu, ContextMenuTarget::desktop, -1, 1000, 700, 1024, 768, 52));
    graphics_rect_t bounds = context_menu_bounds(&menu);
    assert(bounds.x == 848 && bounds.y == 648 && bounds.width == 176 && bounds.height == 68);
    assert(context_menu_target(&menu) == ContextMenuTarget::desktop);
    assert(context_menu_window(&menu) == -1);
    assert(context_menu_action_at(&menu, bounds.x, bounds.y) == ContextMenuAction::open_start);
    assert(context_menu_action_at(&menu, bounds.x + 5, bounds.y + 33) ==
           ContextMenuAction::open_start);
    assert(context_menu_action_at(&menu, bounds.x + 5, bounds.y + 34) ==
           ContextMenuAction::refresh_desktop);
    assert(context_menu_action_at(&menu, bounds.x + 5, bounds.y + 67) ==
           ContextMenuAction::refresh_desktop);
    assert(context_menu_action_at(&menu, bounds.x + bounds.width, bounds.y) ==
           ContextMenuAction::none);
    DrawCapture capture;
    context_menu_draw(&menu, &capture, capture_rect, capture_text);
    assert(capture.rectangles == 2 && capture.texts == 2);
    assert(std::strcmp(capture.first_text, "Open Start menu") == 0);
    assert(std::strcmp(capture.second_text, "Refresh desktop") == 0);

    assert(context_menu_open(&menu, ContextMenuTarget::window, 7, -20, -30, 1024, 768, 52));
    bounds = context_menu_bounds(&menu);
    assert(bounds.x == 0 && bounds.y == 0 && context_menu_window(&menu) == 7);
    assert(context_menu_action_at(&menu, 1, 1) == ContextMenuAction::restore_maximize);
    assert(context_menu_action_at(&menu, 1, 34) == ContextMenuAction::close_window);
    capture = {};
    context_menu_draw(&menu, &capture, capture_rect, capture_text);
    assert(capture.rectangles == 2 && capture.texts == 2);
    assert(std::strcmp(capture.first_text, "Restore / Maximize") == 0);
    assert(std::strcmp(capture.second_text, "Close window") == 0);
    context_menu_close(&menu);
    assert(!context_menu_is_open(&menu));
    assert(context_menu_action_at(&menu, 1, 1) == ContextMenuAction::none);
    capture = {};
    context_menu_draw(&menu, &capture, capture_rect, capture_text);
    assert(capture.rectangles == 0 && capture.texts == 0);
    return 0;
}
