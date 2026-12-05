#include <stdint.h>
extern "C" {
#include <kernel/desktop.h>
#include <kernel/graphics.h>
#include <kernel/input.h>
#include <kernel/log.h>
#include <kernel/scheduler.h>
#include <kernel/string.h>
}

namespace {
constexpr uint32_t navy = 0x18243a, panel = 0x101827, white = 0xf2f5fa, accent = 0x4ea5ff,
                   border = 0x8293aa;
enum class Focus : uint8_t { text, button, close };

struct DesktopState {
    int pointer_x, pointer_y;
    int window_x, window_y, window_w, window_h;
    int drag_x, drag_y;
    bool window_visible, window_focused, dragging, drag_moved, left_down, pointer_logged;
    Focus focus;
    char text[96];
    size_t text_length;
    char status[96];
};
DesktopState state{};

void layout_window() {
    int width = static_cast<int>(graphics_width());
    int height = static_cast<int>(graphics_height());
    state.window_w = width < 500 ? width - 24 : 460;
    state.window_h = height < 360 ? height - 60 : 300;
    if (state.window_w < 180)
        state.window_w = 180;
    if (state.window_h < 150)
        state.window_h = 150;
    state.window_x = (width - state.window_w) / 2;
    state.window_y = (height - state.window_h) / 2 - 10;
}

bool inside(int x, int y, int left, int top, int width, int height) {
    return x >= left && y >= top && x < left + width && y < top + height;
}

void render_pointer() {
    int x = state.pointer_x, y = state.pointer_y;
    draw_line(x, y, x, y + 13, 0x05080d);
    draw_line(x + 1, y + 2, x + 7, y + 8, 0x05080d);
    draw_line(x + 2, y + 3, x + 7, y + 9, white);
    draw_line(x + 1, y + 1, x + 1, y + 12, white);
    draw_line(x + 2, y + 11, x + 5, y + 11, 0x05080d);
}

void render_window() {
    int x = state.window_x, y = state.window_y, w = state.window_w, h = state.window_h;
    draw_rect(x + 5, y + 5, w, h, 0x0b1220);
    draw_rect(x, y, w, h, 0xe4e9f0);
    draw_rect(x, y, w, 32, state.window_focused ? 0x263650 : 0x56657a);
    draw_string(x + 12, y + 9, "Welcome to DesktopOS v0.2", white, 0x263650);
    draw_rect(x + w - 27, y + 7, 18, 18, 0xe35e65);
    draw_line(x + w - 23, y + 11, x + w - 13, y + 21, white);
    draw_line(x + w - 13, y + 11, x + w - 23, y + 21, white);
    draw_string(x + 18, y + 48, "Click and drag this title bar.", 0x18243a, 0xe4e9f0);
    draw_string(x + 18, y + 70, "Type into the focused field.", 0x18243a, 0xe4e9f0);
    int field_y = y + 108;
    draw_rect(x + 16, field_y, w - 32, 34, state.focus == Focus::text ? 0xffffff : 0xcbd4df);
    draw_rect(x + 16, field_y, w - 32, 1, state.focus == Focus::text ? accent : border);
    draw_rect(x + 16, field_y + 33, w - 32, 1, border);
    draw_string(x + 22, field_y + 9, state.text, 0x101827,
                state.focus == Focus::text ? 0xffffff : 0xcbd4df);
    int button_y = y + 164;
    draw_rect(x + 18, button_y, 112, 30, state.focus == Focus::button ? 0x287ecb : accent);
    draw_string(x + 39, button_y + 8, "Activate", white,
                state.focus == Focus::button ? 0x287ecb : accent);
    draw_string(x + 18, y + 214, state.status, 0x18243a, 0xe4e9f0);
}

void render() {
    int width = static_cast<int>(graphics_width());
    int height = static_cast<int>(graphics_height());
    graphics_clear(navy);
    for (int y = 0; y < height - 42; y++) {
        uint32_t color = 0x142039 + static_cast<uint32_t>((y * 8 / (height ? height : 1)) << 8);
        draw_line(0, y, width - 1, y, color);
    }
    draw_rect(0, height - 42, width, 42, panel);
    draw_rect(0, height - 42, width, 1, border);
    draw_rect(14, height - 32, 18, 18, accent);
    draw_rect(18, height - 28, 10, 10, white);
    draw_string(42, height - 29, "DesktopOS v0.2", white, panel);
    draw_string(width > 180 ? width - 176 : 4, 12, "x86_64  |  Limine", white, navy);
    if (state.window_visible)
        render_window();
    render_pointer();
    graphics_present();
}

void set_status(const char *message) {
    size_t length = strlen(message);
    if (length >= sizeof(state.status))
        length = sizeof(state.status) - 1;
    memcpy(state.status, message, length);
    state.status[length] = 0;
}

void activate_button() {
    set_status("Button activated");
    log_write(LOG_INFO, "GUI button activated");
}

void close_window() {
    state.window_visible = false;
    state.window_focused = false;
    state.dragging = false;
    set_status("Welcome window closed");
    log_write(LOG_INFO, "GUI welcome window closed");
}

void handle_key(const keyboard_event_t &event) {
    if (event.key == INPUT_KEY_RESET) {
        state.text_length = 0;
        state.text[0] = 0;
        return;
    }
    if (!event.pressed)
        return;
    if (event.key == INPUT_KEY_TAB && state.window_visible && state.window_focused) {
        state.focus = state.focus == Focus::text     ? Focus::button
                      : state.focus == Focus::button ? Focus::close
                                                     : Focus::text;
        return;
    }
    if (!state.window_visible || !state.window_focused)
        return;
    if (event.key == INPUT_KEY_ENTER || event.key == ' ') {
        if (state.focus == Focus::button)
            activate_button();
        else if (state.focus == Focus::close)
            close_window();
        else
            klogf(LOG_INFO, "GUI text submitted: %s", state.text);
        return;
    }
    if (state.focus == Focus::text && event.key == INPUT_KEY_BACKSPACE) {
        if (state.text_length) {
            state.text[--state.text_length] = 0;
        }
        return;
    }
    if (state.focus == Focus::text && event.ascii >= 32 && event.ascii < 127 &&
        state.text_length + 1 < sizeof(state.text)) {
        state.text[state.text_length++] = static_cast<char>(event.ascii);
        state.text[state.text_length] = 0;
    }
}

void handle_mouse(const mouse_event_t &event) {
    int width = static_cast<int>(graphics_width()), height = static_cast<int>(graphics_height());
    state.pointer_x += event.dx;
    state.pointer_y += event.dy;
    if (state.pointer_x < 0)
        state.pointer_x = 0;
    if (state.pointer_y < 0)
        state.pointer_y = 0;
    if (state.pointer_x >= width)
        state.pointer_x = width - 1;
    if (state.pointer_y >= height)
        state.pointer_y = height - 1;
    if (!state.pointer_logged && (event.dx || event.dy)) {
        state.pointer_logged = true;
        log_write(LOG_INFO, "GUI pointer moved");
    }
    bool down = event.buttons & 1;
    if (state.dragging && down) {
        if (event.dx || event.dy)
            state.drag_moved = true;
        state.window_x = state.pointer_x - state.drag_x;
        state.window_y = state.pointer_y - state.drag_y;
        if (state.window_x < 0)
            state.window_x = 0;
        if (state.window_y < 0)
            state.window_y = 0;
        if (state.window_x + state.window_w > width)
            state.window_x = width - state.window_w;
        if (state.window_y + state.window_h > height - 42)
            state.window_y = height - 42 - state.window_h;
    }
    if (down && !state.left_down && state.window_visible) {
        int x = state.window_x, y = state.window_y, w = state.window_w;
        if (inside(state.pointer_x, state.pointer_y, x + w - 30, y + 4, 26, 25)) {
            state.window_focused = true;
            state.focus = Focus::close;
            close_window();
        } else if (inside(state.pointer_x, state.pointer_y, x + 18, y + 164, 112, 30)) {
            state.window_focused = true;
            state.focus = Focus::button;
            activate_button();
        } else if (inside(state.pointer_x, state.pointer_y, x + 16, y + 108, w - 32, 34)) {
            state.window_focused = true;
            state.focus = Focus::text;
        } else if (inside(state.pointer_x, state.pointer_y, x, y, w, 32)) {
            state.window_focused = true;
            state.focus = Focus::text;
            state.dragging = true;
            state.drag_x = state.pointer_x - x;
            state.drag_y = state.pointer_y - y;
        } else if (inside(state.pointer_x, state.pointer_y, x, y, w, state.window_h)) {
            state.window_focused = true;
            state.focus = Focus::text;
        } else {
            state.window_focused = false;
        }
    }
    if (!down) {
        state.dragging = false;
        if (state.drag_moved) {
            state.drag_moved = false;
            log_write(LOG_INFO, "GUI window dragged");
        }
    }
    state.left_down = down;
}
} // namespace

extern "C" void desktop_init(void) {
    state = {};
    layout_window();
    state.pointer_x = static_cast<int>(graphics_width() / 2);
    state.pointer_y = static_cast<int>(graphics_height() / 2);
    state.window_visible = true;
    state.window_focused = true;
    state.focus = Focus::text;
    state.text[0] = 0;
    set_status("Ready");
    render();
}

extern "C" void desktop_task(void *unused) {
    (void)unused;
    log_write(LOG_INFO, "Interactive desktop thread started");
    for (;;) {
        input_process();
        input_log_irq_progress();
        keyboard_event_t key;
        bool changed = false;
        while (keyboard_event_pop(&key)) {
            handle_key(key);
            changed = true;
        }
        mouse_event_t mouse;
        while (mouse_event_pop(&mouse)) {
            handle_mouse(mouse);
            changed = true;
        }
        if (changed)
            render();
        __asm__ volatile("sti; hlt");
    }
}
