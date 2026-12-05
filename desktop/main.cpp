#include <stdint.h>
extern "C" {
#include <kernel/graphics.h>
}
static constexpr uint32_t navy = 0x18243a, panel = 0x101827, white = 0xf2f5fa, accent = 0x4ea5ff,
                          border = 0x8293aa;
extern "C" void desktop_init(void) {
    const int w = (int)graphics_width(), h = (int)graphics_height();
    graphics_clear(navy);
    for (int y = 0; y < h - 42; y++) {
        uint32_t c = 0x142039 + (uint32_t)((y * 8 / (h ? h : 1)) << 8);
        draw_line(0, y, w - 1, y, c);
    }
    draw_rect(0, h - 42, w, 42, panel);
    draw_rect(0, h - 42, w, 1, border);
    draw_rect(14, h - 32, 18, 18, accent);
    draw_rect(18, h - 28, 10, 10, white);
    draw_string(42, h - 29, "DesktopOS v0.1", white, panel);
    draw_string(w > 180 ? w - 176 : 4, 12, "x86_64  |  Limine", white, navy);
    int ww = w < 500 ? w - 32 : 460, wh = h < 340 ? h - 72 : 280;
    int wx = (w - ww) / 2, wy = (h - wh) / 2 - 12;
    if (ww < 160 || wh < 100) {
        draw_string(8, 32, "Welcome to DesktopOS v0.1", white, navy);
        graphics_present();
        return;
    }
    draw_rect(wx + 5, wy + 5, ww, wh, 0x0b1220);
    draw_rect(wx, wy, ww, wh, 0xe4e9f0);
    draw_rect(wx, wy, ww, 30, 0x263650);
    draw_rect(wx, wy + 30, ww, wh - 30, 0xe4e9f0);
    draw_string(wx + 12, wy + 8, "Welcome to DesktopOS", white, 0x263650);
    draw_circle(wx + ww - 17, wy + 15, 5, 0xff7777);
    draw_string(wx + 20, wy + 58, "Your x86_64 desktop is running.", 0x18243a, 0xe4e9f0);
    draw_string(wx + 20, wy + 84, "Kernel: v0.1  |  Firmware: Limine", 0x18243a, 0xe4e9f0);
    draw_string(wx + 20, wy + 116, "Build: freestanding debug/release", 0x18243a, 0xe4e9f0);
    draw_rect(wx + 20, wy + wh - 52, ww - 40, 1, border);
    draw_rect(wx + 20, wy + wh - 38, 92, 24, accent);
    draw_string(wx + 39, wy + 42 + wh - 80, "Ready", white, accent);
    graphics_present();
}
