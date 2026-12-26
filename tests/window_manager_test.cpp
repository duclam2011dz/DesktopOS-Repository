#include "../gui/window_manager.h"
#include <cassert>

using namespace desktopos::gui;

int main() {
    WindowManager manager{};
    window_manager_init(&manager);
    assert(manager.focused == -1 && manager.count == 0);

    int terminal = window_manager_open(&manager, 0, "terminal", 1024, 768, 52);
    assert(terminal == 0 && manager.focused == terminal && manager.count == 1);
    assert(manager.windows[terminal].w == 560 && manager.windows[terminal].h == 360);
    assert(window_manager_open(&manager, 0, "terminal", 1024, 768, 52) == terminal);
    assert(manager.count == 1);

    int explorer = window_manager_open(&manager, 1, "explorer", 1024, 768, 52);
    assert(explorer == 1 && manager.count == 2 && manager.order[1] == explorer);
    manager.windows[terminal].minimized = true;
    assert(window_manager_focus(&manager, terminal));
    assert(!manager.windows[terminal].minimized && manager.order[1] == terminal);
    assert(window_manager_toggle_maximize(&manager, explorer, 1024, 768, 52));
    assert(manager.windows[explorer].maximized && manager.windows[explorer].w == 1024 &&
           manager.windows[explorer].h == 716);
    assert(window_manager_toggle_maximize(&manager, explorer, 1024, 768, 52));
    assert(!manager.windows[explorer].maximized && manager.windows[explorer].w == 540 &&
           manager.windows[explorer].h == 390);

    assert(window_manager_close(&manager, explorer));
    assert(!manager.windows[explorer].visible && manager.focused == terminal && manager.count == 1);
    assert(!window_manager_close(&manager, explorer));
    assert(!window_manager_focus(&manager, -1));
    assert(window_manager_open(&manager, 1, "explorer", 1024, 768, 52) == explorer);

    for (uint8_t app = 2; app < max_windows; app++) {
        const char *id = app == 2 ? "settings" : "test-app";
        assert(window_manager_open(&manager, app, id, 1024, 768, 52) >= 0);
    }
    assert(manager.count == max_windows);
    assert(window_manager_open(&manager, 42, "overflow", 1024, 768, 52) == -1);
    assert(window_manager_open(&manager, 42, "invalid", 8, 10, 52) == -1);
    return 0;
}
