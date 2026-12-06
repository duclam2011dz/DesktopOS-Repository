#include <stdint.h>
extern "C" {
#include "vfs.h"
#include <kernel/config.h>
#include <kernel/desktop.h>
#include <kernel/graphics.h>
#include <kernel/input.h>
#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/scheduler.h>
#include <kernel/string.h>
#include <kernel/time.h>
}

namespace {
constexpr int taskbar_h = 52, title_h = 34, max_windows = 16;
constexpr int start_x = 12, start_w = 360, start_h = 318, start_gap = 8;
constexpr uint32_t max_surface_width = 1920, max_surface_height = 1080;
constexpr uint32_t blur_width = 960, blur_height = 32;
constexpr uint32_t ink = 0x14263d, white = 0xf7fbff, glass = 0xb8d5ed;
enum App : uint8_t { explorer, terminal, settings, about, system_info, app_count };
constexpr const char *timezones[] = {"UTC", "America/New_York", "Europe/London", "Asia/Ho_Chi_Minh",
                                     "Asia/Tokyo"};
struct AppInfo {
    const char *name;
    const char *icon;
};
constexpr AppInfo registry[app_count] = {
    {"File Explorer", "/usr/share/desktopos/assets/graphics/icon-explorer.rgba"},
    {"Terminal", "/usr/share/desktopos/assets/graphics/icon-terminal.rgba"},
    {"Settings", "/usr/share/desktopos/assets/graphics/icon-settings.rgba"},
    {"About DesktopOS", "/usr/share/desktopos/assets/graphics/icon-about.rgba"},
    {"System Information", "/usr/share/desktopos/assets/graphics/icon-system-info.rgba"}};
struct Window {
    App app;
    int x, y, w, h;
    int restore_x, restore_y, restore_w, restore_h;
    bool visible, minimized, maximized;
};
struct Desktop {
    Window windows[max_windows];
    graphics_texture_t wallpaper, taskbar, icons[app_count], cursor;
    int order[max_windows], count, focused, pointer_x, pointer_y, drag_dx, drag_dy;
    bool dragging, resizing, left_down, right_down, start_open, context_open;
    bool classic_theme;
    int context_window, context_x, context_y;
    bool pointer_logged;
    App selected;
    char command[96], output[8][96];
    size_t command_len;
    uint64_t last_clock;
    char clock_text[24], date_text[16];
    uint32_t perf_frames;
    uint64_t perf_cycles;
    bool perf_enabled;
    bool taskbar_blur_valid;
    bool initial_scene, redraw_windows;
    graphics_rect_t previous_windows[max_windows];
    int previous_window_count;
    graphics_rect_t previous_pointer;
    bool previous_pointer_valid, previous_start;
    graphics_rect_t previous_context;
    bool previous_context_open;
} state{};
uint32_t wallpaper_cache[max_surface_width * max_surface_height];
uint32_t blur_pixels[blur_width * blur_height];
uint32_t blur_work[blur_width * blur_height];
graphics_surface_t wallpaper_surface{};
graphics_surface_t blur_surface{};

bool inside(int x, int y, int l, int t, int w, int h) {
    return x >= l && y >= t && x < l + w && y < t + h;
}
bool overlaps(graphics_rect_t a, graphics_rect_t b) {
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
}
uint64_t read_tsc() {
    uint32_t low, high;
    __asm__ volatile("rdtsc" : "=a"(low), "=d"(high));
    return ((uint64_t)high << 32) | low;
}
void copy_frame_row(uint8_t *destination, const uint8_t *source, size_t bytes) {
    size_t words = bytes / sizeof(uint64_t);
    __asm__ volatile("cld; rep movsq" : "+D"(destination), "+S"(source), "+c"(words) : : "memory");
}
void restore_background(graphics_surface_t *canvas, graphics_rect_t rect) {
    int32_t left = rect.x < 0 ? 0 : rect.x;
    int32_t top = rect.y < 0 ? 0 : rect.y;
    int32_t right = rect.x + rect.width;
    int32_t bottom = rect.y + rect.height;
    if (right > (int32_t)canvas->width)
        right = (int32_t)canvas->width;
    if (bottom > (int32_t)canvas->height)
        bottom = (int32_t)canvas->height;
    if (right <= left || bottom <= top)
        return;
    if (!wallpaper_surface.pixels) {
        graphics_surface_fill(canvas, {left, top, right - left, bottom - top}, 0x173b62ff);
        return;
    }
    size_t bytes = (size_t)(right - left) * sizeof(uint32_t);
    for (int32_t y = top; y < bottom; y++)
        copy_frame_row(canvas->pixels + (size_t)y * canvas->stride + (size_t)left * 4,
                       wallpaper_surface.pixels + (size_t)y * wallpaper_surface.stride +
                           (size_t)left * 4,
                       bytes);
    graphics_invalidate({left, top, right - left, bottom - top});
}
uint32_t average_four(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    uint32_t value = 0;
    for (unsigned shift = 0; shift < 32; shift += 8)
        value |= (((((a >> shift) & 255) + ((b >> shift) & 255) + ((c >> shift) & 255) +
                    ((d >> shift) & 255) + 2) /
                   4)
                  << shift);
    return value;
}
void blur_taskbar(graphics_surface_t *canvas, int width, int y) {
    // The translucent background is stable between explicit desktop changes.
    // Keep the Gaussian result cached; taskbar foreground is repainted each frame.
    if (state.taskbar_blur_valid)
        return;
    uint32_t low_width = (uint32_t)(width + 1) / 2;
    uint32_t low_height = (taskbar_h + 1) / 2;
    if (low_width > blur_width || low_height > blur_height ||
        !graphics_surface_init(&blur_surface, blur_pixels, low_width, low_height,
                               low_width * sizeof(uint32_t)))
        return;
    for (uint32_t py = 0; py < low_height; py++)
        for (uint32_t px = 0; px < low_width; px++) {
            uint32_t x0 = px * 2, y0 = (uint32_t)y + py * 2;
            uint32_t x1 = x0 + 1 < (uint32_t)width ? x0 + 1 : x0;
            uint32_t y1 = y0 + 1 < (uint32_t)(y + taskbar_h) ? y0 + 1 : y0;
            const uint32_t *row0 =
                (const uint32_t *)(const void *)(canvas->pixels + (size_t)y0 * canvas->stride);
            const uint32_t *row1 =
                (const uint32_t *)(const void *)(canvas->pixels + (size_t)y1 * canvas->stride);
            blur_pixels[(size_t)py * low_width + px] =
                average_four(row0[x0], row0[x1], row1[x0], row1[x1]);
        }
    (void)graphics_surface_blur_gaussian(&blur_surface,
                                         {0, 0, (int32_t)low_width, (int32_t)low_height}, 1,
                                         blur_work, (size_t)low_width * low_height);
    for (uint32_t py = 0; py < low_height; py++)
        for (uint32_t px = 0; px < low_width; px++) {
            uint32_t color = blur_pixels[(size_t)py * low_width + px];
            uint32_t x0 = px * 2, y0 = (uint32_t)y + py * 2;
            uint32_t x1 = x0 + 1 < (uint32_t)width ? x0 + 1 : x0;
            uint32_t y1 = y0 + 1 < (uint32_t)(y + taskbar_h) ? y0 + 1 : y0;
            uint32_t *row0 = (uint32_t *)(void *)(canvas->pixels + (size_t)y0 * canvas->stride);
            uint32_t *row1 = (uint32_t *)(void *)(canvas->pixels + (size_t)y1 * canvas->stride);
            row0[x0] = row0[x1] = row1[x0] = row1[x1] = color;
        }
    graphics_invalidate({0, y, width, taskbar_h});
    state.taskbar_blur_valid = true;
}
void text(int x, int y, const char *s, uint32_t fg = ink) { draw_string_transparent(x, y, s, fg); }
void copy_text(char *dst, size_t cap, const char *src) {
    size_t n = strlen(src);
    if (n >= cap)
        n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
}
void output_line(const char *s) {
    for (unsigned i = 7; i > 0; i--)
        memcpy(state.output[i], state.output[i - 1], sizeof(state.output[i]));
    copy_text(state.output[0], sizeof(state.output[0]), s);
}
int app_window(App app) {
    for (int i = 0; i < max_windows; i++)
        if (state.windows[i].visible && state.windows[i].app == app)
            return i;
    return -1;
}
void focus(int index) {
    if (index < 0 || index >= max_windows || !state.windows[index].visible)
        return;
    state.windows[index].minimized = false;
    state.redraw_windows = true;
    state.focused = index;
    for (int i = 0; i < state.count; i++)
        if (state.order[i] == index) {
            for (int j = i; j + 1 < state.count; j++)
                state.order[j] = state.order[j + 1];
            state.count--;
            break;
        }
    state.order[state.count++] = index;
}
void open_app(App app) {
    int existing = app_window(app);
    if (existing >= 0) {
        focus(existing);
        return;
    }
    int slot = -1;
    for (int i = 0; i < max_windows; i++)
        if (!state.windows[i].visible) {
            slot = i;
            break;
        }
    if (slot < 0) {
        log_write(LOG_WARN, "GUI window limit reached");
        return;
    }
    int sw = (int)graphics_width(), sh = (int)graphics_height();
    int w = app == terminal   ? 560
            : app == explorer ? 540
                              : 440,
        h = app == terminal   ? 360
            : app == explorer ? 390
                              : 300;
    if (w > sw - 24)
        w = sw - 24;
    if (h > sh - taskbar_h - 24)
        h = sh - taskbar_h - 24;
    state.windows[slot] = {app,
                           (sw - w) / 2 + (state.count % 5) * 18,
                           (sh - taskbar_h - h) / 2 + (state.count % 5) * 16,
                           w,
                           h,
                           0,
                           0,
                           0,
                           0,
                           true,
                           false,
                           false};
    focus(slot);
    state.start_open = false;
    if (app == terminal && state.output[0][0] == 0) {
        output_line("DesktopOS terminal. Type help.");
    }
    klogf(LOG_INFO, "GUI application opened: %s", registry[app].name);
}
void close_window(int index) {
    if (index < 0 || index >= max_windows)
        return;
    state.windows[index].visible = false;
    state.redraw_windows = true;
    state.windows[index].minimized = false;
    for (int i = 0; i < state.count; i++)
        if (state.order[i] == index) {
            for (int j = i; j + 1 < state.count; j++)
                state.order[j] = state.order[j + 1];
            state.count--;
            break;
        }
    state.focused = state.count ? state.order[state.count - 1] : -1;
}
void toggle_maximize(int index) {
    if (index < 0 || index >= max_windows)
        return;
    Window &w = state.windows[index];
    if (!w.visible)
        return;
    int screen_w = (int)graphics_width();
    int screen_h = (int)graphics_height();
    if (!w.maximized) {
        w.restore_x = w.x;
        w.restore_y = w.y;
        w.restore_w = w.w;
        w.restore_h = w.h;
        w.x = 0;
        w.y = 0;
        w.w = screen_w;
        w.h = screen_h - taskbar_h;
        w.maximized = true;
    } else {
        w.x = w.restore_x;
        w.y = w.restore_y;
        w.w = w.restore_w;
        w.h = w.restore_h;
        w.maximized = false;
    }
    state.redraw_windows = true;
    focus(index);
    klogf(LOG_INFO, "GUI window %s", w.maximized ? "maximized" : "restored");
}
void draw_icon(App app, int x, int y) {
    if (state.icons[app].pixels)
        graphics_draw_texture(&state.icons[app], {x, y, 48, 48});
    else
        draw_rect(x, y, 48, 48, 0x368dd2);
    int label_width = (int)strlen(registry[app].name) * 8 + 12;
    int label_x = x + 24 - label_width / 2;
    if (label_x < 2)
        label_x = 2;
    graphics_surface_t *canvas = graphics_framebuffer_surface();
    graphics_surface_fill_rounded(canvas, {label_x, y + 51, label_width, 19}, 5, 0x092c4eaa);
    draw_string_transparent(label_x + 6, y + 53, registry[app].name, white);
}
void draw_explorer(Window &w) {
    const vfs_node_t *dir = vfs_lookup("/usr/share/desktopos/assets");
    text(w.x + 16, w.y + title_h + 16, "Initramfs  /usr/share/desktopos/assets");
    int y = w.y + title_h + 44;
    if (dir && dir->children)
        for (const vfs_node_t *n = dir->children; n && y < w.y + w.h - 16; n = n->next, y += 20) {
            draw_string_transparent(w.x + 20, y, n->name, ink);
            if (n->type == VFS_DIRECTORY)
                draw_string_transparent(w.x + 8, y, "[D]", 0x287ecb);
        }
    else
        text(w.x + 20, y, "No entries available");
}
void draw_terminal(Window &w) {
    draw_rect(w.x + 10, w.y + title_h + 10, w.w - 20, w.h - title_h - 20, 0x101923);
    int y = w.y + title_h + 22;
    for (unsigned i = 0; i < 8; i++)
        if (state.output[i][0]) {
            draw_string_transparent(w.x + 18, y, state.output[i], 0xb8f2c2);
            y += 18;
        }
    draw_string_transparent(w.x + 18, w.y + w.h - 30, "> ", white);
    draw_string_transparent(w.x + 34, w.y + w.h - 30, state.command, white);
}
void draw_app_body(Window &w) {
    switch (w.app) {
    case explorer:
        draw_explorer(w);
        break;
    case terminal:
        draw_terminal(w);
        break;
    case settings:
        text(w.x + 18, w.y + title_h + 20, "Timezone (click to cycle):");
        text(w.x + 30, w.y + title_h + 52, timezone_current());
        text(w.x + 18, w.y + title_h + 94,
             state.classic_theme ? "Theme: Classic (click for Aero)"
                                 : "Theme: Aero (click for Classic)");
        text(w.x + 18, w.y + title_h + 144, "Changes are temporary until shutdown.");
        break;
    case about:
        text(w.x + 20, w.y + title_h + 28, "DesktopOS " DESKTOPOS_VERSION);
        text(w.x + 20, w.y + title_h + 58, "A small x86_64 Limine-based desktop OS.");
        text(w.x + 20, w.y + title_h + 88, "Built with AssetForge generated artwork.");
        break;
    case system_info: {
        char line[64];
        ksnprintf(line, sizeof(line), "Architecture: x86_64");
        text(w.x + 18, w.y + title_h + 20, line);
        ksnprintf(line, sizeof(line), "Uptime ticks: %llu", (unsigned long long)scheduler_ticks());
        text(w.x + 18, w.y + title_h + 48, line);
        ksnprintf(line, sizeof(line), "Framebuffer: %ux%u", (unsigned)graphics_width(),
                  (unsigned)graphics_height());
        text(w.x + 18, w.y + title_h + 76, line);
        text(w.x + 18, w.y + title_h + 104, "Input: PS/2 Set 2");
        break;
    }
    default:
        break;
    }
}
void draw_window(Window &w, int index) {
    graphics_surface_t *canvas = graphics_framebuffer_surface();
    graphics_surface_fill_rounded(canvas, {w.x - 7, w.y - 5, w.w + 14, w.h + 16}, 12, 0x020a1648);
    graphics_surface_fill_rounded(canvas, {w.x - 2, w.y - 2, w.w + 4, w.h + 4}, 8,
                                  state.focused == index ? 0xe4f2ffff : 0xa8c2d7ff);
    draw_rect(w.x, w.y, w.w, w.h, 0xeaf1f8);
    if (state.classic_theme)
        draw_rect(w.x, w.y, w.w, title_h, state.focused == index ? 0x334e65 : 0x687987);
    else
        graphics_surface_gradient(canvas, {w.x + 2, w.y + 2, w.w - 4, title_h - 2},
                                  state.focused == index ? 0xa9d8f8ee : 0x93b5d0e8,
                                  state.focused == index ? 0x3a78a9f4 : 0x577b9dc8);
    if (state.icons[w.app].pixels)
        graphics_draw_texture(&state.icons[w.app], {w.x + 7, w.y + 5, 24, 24});
    const AppInfo &a = registry[w.app];
    draw_string_transparent(w.x + 36, w.y + 10, a.name, ink);
    graphics_surface_fill_rounded(canvas, {w.x + w.w - 83, w.y + 5, 27, 22}, 4,
                                  state.focused == index ? 0x346b94b8 : 0x60768a99);
    graphics_surface_fill_rounded(canvas, {w.x + w.w - 56, w.y + 5, 27, 22}, 3,
                                  state.focused == index ? 0x3985b2cc : 0x60768a99);
    graphics_surface_fill_rounded(canvas, {w.x + w.w - 29, w.y + 5, 27, 22}, 4,
                                  state.focused == index ? 0xc53543e8 : 0x9a3b47d8);
    draw_line(w.x + w.w - 74, w.y + 16, w.x + w.w - 65, w.y + 16, white);
    draw_rect(w.x + w.w - 47, w.y + 11, 9, 8, 0xf3f7fb);
    draw_rect(w.x + w.w - 46, w.y + 12, 7, 6, 0x567b9d);
    draw_line(w.x + w.w - 21, w.y + 10, w.x + w.w - 11, w.y + 20, white);
    draw_line(w.x + w.w - 11, w.y + 10, w.x + w.w - 21, w.y + 20, white);
    draw_app_body(w);
    draw_rect(w.x, w.y + title_h, 1, w.h - title_h, 0xb6c8d8);
    draw_rect(w.x + w.w - 1, w.y + title_h, 1, w.h - title_h, 0xb6c8d8);
    draw_rect(w.x, w.y + w.h - 1, w.w, 1, 0x8da6bb);
    draw_line(w.x + w.w - 13, w.y + w.h - 5, w.x + w.w - 5, w.y + w.h - 13, 0x58738d);
}
void draw_clock() {
    kernel_datetime_t dt{};
    if (!clock_read_local(&dt)) {
        copy_text(state.clock_text, sizeof(state.clock_text), "--:--");
        copy_text(state.date_text, sizeof(state.date_text), "--/--/----");
        return;
    }
    state.clock_text[0] = (char)('0' + dt.hour / 10);
    state.clock_text[1] = (char)('0' + dt.hour % 10);
    state.clock_text[2] = ':';
    state.clock_text[3] = (char)('0' + dt.minute / 10);
    state.clock_text[4] = (char)('0' + dt.minute % 10);
    state.clock_text[5] = 0;
    state.date_text[0] = (char)('0' + dt.month / 10);
    state.date_text[1] = (char)('0' + dt.month % 10);
    state.date_text[2] = '/';
    state.date_text[3] = (char)('0' + dt.day / 10);
    state.date_text[4] = (char)('0' + dt.day % 10);
    state.date_text[5] = '/';
    state.date_text[6] = (char)('0' + dt.year / 1000 % 10);
    state.date_text[7] = (char)('0' + dt.year / 100 % 10);
    state.date_text[8] = (char)('0' + dt.year / 10 % 10);
    state.date_text[9] = (char)('0' + dt.year % 10);
    state.date_text[10] = 0;
}
void render(bool clock_refresh = false) {
    uint64_t frame_begin = state.perf_enabled ? read_tsc() : 0;
    int sw = (int)graphics_width(), sh = (int)graphics_height();
    graphics_surface_t *canvas = graphics_framebuffer_surface();
    int ty = sh - taskbar_h;
    bool first_frame = !state.initial_scene;
    if (first_frame) {
        state.initial_scene = true;
        state.redraw_windows = true;
    }
    bool pointer_moved =
        state.previous_pointer_valid && (state.pointer_x != state.previous_pointer.x ||
                                         state.pointer_y != state.previous_pointer.y);
    graphics_rect_t pointer_rect = {state.pointer_x, state.pointer_y, 24, 24};
    bool pointer_over_window = false;
    for (int i = 0; i < max_windows; i++) {
        const Window &w = state.windows[i];
        if (w.visible && !w.minimized &&
            overlaps(pointer_rect, {w.x - 8, w.y - 6, w.w + 16, w.h + 18})) {
            pointer_over_window = true;
            break;
        }
    }
    bool redraw_windows = state.redraw_windows || pointer_moved ||
                          (clock_refresh && pointer_over_window) || state.previous_start ||
                          state.start_open || state.previous_context_open || state.context_open;
    bool redraw_pointer = pointer_moved || redraw_windows || state.pointer_y >= ty;
    if (redraw_windows) {
        for (int i = 0; i < state.previous_window_count; i++)
            restore_background(canvas, state.previous_windows[i]);
        state.previous_window_count = 0;
    }
    if (state.previous_pointer_valid && redraw_pointer)
        restore_background(canvas, state.previous_pointer);
    if (pointer_moved)
        restore_background(canvas, {state.pointer_x, state.pointer_y, 24, 24});
    if (state.previous_start)
        restore_background(canvas,
                           {start_x - 4, ty - start_h - start_gap - 4, start_w + 8, start_h + 8});
    if (state.previous_context_open)
        restore_background(canvas, state.previous_context);
    if (first_frame)
        restore_background(canvas, {0, 0, sw, sh});
    else
        restore_background(canvas, {0, ty, sw, taskbar_h});
    if (redraw_windows) {
        for (int i = 0; i < app_count; i++)
            draw_icon((App)i, 24, 24 + i * 94);
        for (int n = 0; n < state.count; n++) {
            int i = state.order[n];
            if (state.windows[i].visible && !state.windows[i].minimized) {
                Window &w = state.windows[i];
                state.previous_windows[state.previous_window_count++] = {w.x - 8, w.y - 6, w.w + 16,
                                                                         w.h + 18};
                draw_window(w, i);
            }
        }
        state.redraw_windows = false;
    }
    blur_taskbar(canvas, sw, ty);
    if (state.taskbar.pixels && !state.classic_theme)
        graphics_draw_texture(&state.taskbar, {0, ty, sw, taskbar_h});
    else if (state.classic_theme)
        draw_rect(0, ty, sw, taskbar_h, 0x48596a);
    else
        draw_rect(0, ty, sw, taskbar_h, glass);
    draw_rect(0, ty, sw, 1, 0xf4fbff);
    draw_rect(0, ty + taskbar_h - 3, sw, 3, 0x18334b);
    graphics_surface_fill_rounded(canvas, {12, ty + 7, 39, 39}, 20, 0x123a71ff);
    graphics_surface_fill_rounded(canvas, {14, ty + 8, 35, 20}, 17, 0x90c7f3a0);
    graphics_surface_fill_rounded(canvas, {18, ty + 10, 27, 10}, 8, 0xc9edff64);
    graphics_surface_fill_rounded(canvas, {19, ty + 18, 25, 21}, 12, 0x176abfff);
    draw_rect(25, ty + 23, 7, 7, 0xeaf8ff);
    draw_rect(34, ty + 22, 7, 7, 0xc8edff);
    draw_rect(24, ty + 32, 7, 7, 0x9bd8ff);
    draw_rect(33, ty + 31, 7, 7, 0xf2fbff);
    draw_string_transparent(58, ty + 18, "DesktopOS", state.classic_theme ? white : ink);
    if (state.start_open) {
        int menu_y = ty - start_h - start_gap;
        graphics_surface_fill_rounded(canvas, {start_x - 4, menu_y - 4, start_w + 8, start_h + 8},
                                      12, 0x020a164c);
        graphics_surface_fill_rounded(canvas, {start_x, menu_y, start_w, start_h}, 9, 0xeaf4fcf5);
        graphics_surface_gradient(canvas, {start_x + 2, menu_y + 2, start_w - 4, 44}, 0xbce4f8f2,
                                  0x699bc4e8);
        graphics_surface_fill_rounded(canvas, {start_x + 12, menu_y + 9, 28, 28}, 14, 0x246dbbff);
        draw_rect(start_x + 19, menu_y + 16, 6, 6, 0xffffff);
        draw_rect(start_x + 27, menu_y + 16, 6, 6, 0xd5efff);
        draw_rect(start_x + 19, menu_y + 24, 6, 6, 0xb8e0ff);
        draw_rect(start_x + 27, menu_y + 24, 6, 6, 0xf4fbff);
        draw_string_transparent(start_x + 50, menu_y + 15, "DESKTOPOS PROGRAMS", ink);
        graphics_surface_fill_rounded(canvas, {start_x + 226, menu_y + 48, 126, 216}, 5,
                                      0x7badd0a4);
        draw_rect(start_x + 220, menu_y + 48, 1, 216, 0xa5bdcf);
        for (int a = 0; a < app_count; a++) {
            int row_y = menu_y + 55 + a * 39;
            if (state.icons[a].pixels)
                graphics_draw_texture(&state.icons[a], {start_x + 18, row_y, 27, 27});
            draw_string_transparent(start_x + 54, row_y + 6, registry[a].name, ink);
        }
        draw_string_transparent(start_x + 242, menu_y + 62, "MY FILES", ink);
        draw_string_transparent(start_x + 242, menu_y + 98, "SETTINGS", ink);
        draw_string_transparent(start_x + 242, menu_y + 134, "SYSTEM INFO", ink);
        draw_string_transparent(start_x + 242, menu_y + 170, "TIME ZONE", ink);
        graphics_surface_gradient(canvas, {start_x + 2, menu_y + start_h - 40, start_w - 4, 38},
                                  0x7597b7d8, 0x3d6286e8);
        draw_string_transparent(start_x + 238, menu_y + start_h - 26, "SHUT DOWN", white);
    }
    if (state.context_open) {
        int menu_y = state.context_y;
        draw_rect(state.context_x, menu_y, 176, 68, 0xf0f4f8);
        draw_rect(state.context_x, menu_y, 176, 1, 0x7893aa);
        if (state.context_window == -2) {
            draw_string(state.context_x + 12, menu_y + 10, "Open Start menu", ink, 0xf0f4f8);
            draw_string(state.context_x + 12, menu_y + 38, "Refresh desktop", ink, 0xf0f4f8);
        } else {
            draw_string(state.context_x + 12, menu_y + 10, "Restore / Maximize", ink, 0xf0f4f8);
            draw_string(state.context_x + 12, menu_y + 38, "Close window", ink, 0xf0f4f8);
        }
    }
    for (int n = 0; n < state.count; n++) {
        int i = state.order[n];
        if (state.windows[i].visible) {
            int bx = 142 + n * 43;
            graphics_surface_fill_rounded(canvas, {bx, ty + 6, 38, 39}, 7,
                                          state.focused == i ? 0x8fc8f26e : 0x618db850);
            if (state.icons[state.windows[i].app].pixels)
                graphics_draw_texture(&state.icons[state.windows[i].app], {bx + 5, ty + 9, 28, 28});
            graphics_surface_fill_rounded(canvas, {bx + 5, ty + 39, 28, 3}, 1,
                                          state.focused == i ? 0xf1fbffff : 0x31557280);
        }
    }
    draw_clock();
    draw_rect(sw - 86, ty + 8, 1, 36, 0x789bb789);
    draw_string_transparent(sw - 78, ty + 8, state.clock_text, ink);
    draw_string_transparent(sw - 78, ty + 27, state.date_text, ink);
    if (redraw_pointer) {
        if (state.cursor.pixels)
            graphics_draw_texture(&state.cursor, {state.pointer_x, state.pointer_y, 24, 24});
        else {
            draw_line(state.pointer_x, state.pointer_y, state.pointer_x, state.pointer_y + 13,
                      0x05080d);
            draw_line(state.pointer_x + 1, state.pointer_y + 1, state.pointer_x + 7,
                      state.pointer_y + 8, white);
        }
    }
    state.previous_pointer = {state.pointer_x, state.pointer_y, 24, 24};
    state.previous_pointer_valid = true;
    state.previous_start = state.start_open;
    state.previous_context = {state.context_x, state.context_y, 176, 68};
    state.previous_context_open = state.context_open;
    if (first_frame)
        graphics_dirty_reset((uint32_t)sw, (uint32_t)sh);
    graphics_present();
    if (first_frame)
        log_write(LOG_INFO, "DESKTOP_FIRST_FRAME_PRESENTED");
    if (state.perf_enabled) {
        state.perf_cycles += read_tsc() - frame_begin;
        state.perf_frames++;
        if (state.perf_frames == 32) {
            klogf(LOG_INFO, "GUI_PERF frames=32 cycles=%llu",
                  (unsigned long long)state.perf_cycles);
            state.perf_enabled = false;
        }
    }
}
void terminal_command() {
    state.command[state.command_len] = 0;
    klogf(LOG_INFO, "Terminal command: %s", state.command);
    if (!strcmp(state.command, "help")) {
        output_line("help ls cat about mem uptime");
    } else if (!strcmp(state.command, "about")) {
        output_line("DesktopOS v0.3.0 x86_64");
    } else if (!strcmp(state.command, "mem")) {
        uint64_t total, free_pages, heap_used;
        char line[96];
        memory_stats(&total, &free_pages, &heap_used);
        ksnprintf(line, sizeof(line), "RAM %llu/%llu pages free, heap %llu bytes",
                  (unsigned long long)free_pages, (unsigned long long)total,
                  (unsigned long long)heap_used);
        output_line(line);
    } else if (!strcmp(state.command, "uptime")) {
        char b[64];
        ksnprintf(b, sizeof(b), "ticks: %llu", (unsigned long long)scheduler_ticks());
        output_line(b);
    } else if (!strcmp(state.command, "ls")) {
        const vfs_node_t *n = vfs_root()->children;
        for (; n; n = n->next)
            output_line(n->name);
    } else if (!memcmp(state.command, "cat ", 4)) {
        const vfs_node_t *n = vfs_lookup(state.command + 4);
        if (n && n->type == VFS_FILE) {
            char b[96];
            size_t got = 0;
            vfs_read(n, 0, b, sizeof(b) - 1, &got);
            b[got] = 0;
            output_line(b);
        } else
            output_line("file not found");
    } else if (state.command_len)
        output_line("unknown command (type help)");
    state.command_len = 0;
    state.command[0] = 0;
}
void handle_key(const keyboard_event_t &e) {
    if (!e.pressed)
        return;
    if ((e.modifiers & (INPUT_MOD_CTRL | INPUT_MOD_ALT)) == (INPUT_MOD_CTRL | INPUT_MOD_ALT) &&
        (e.key == INPUT_KEY_T || e.ascii == 't' || e.ascii == 'T')) {
        open_app(terminal);
        return;
    }
    if (e.key == INPUT_KEY_ESCAPE) {
        state.start_open = false;
        state.context_open = false;
        state.redraw_windows = true;
        return;
    }
    if (state.focused < 0)
        return;
    Window &w = state.windows[state.focused];
    if (w.app != terminal)
        return;
    state.redraw_windows = true;
    if (e.key == INPUT_KEY_ENTER) {
        terminal_command();
        return;
    }
    if (e.key == INPUT_KEY_BACKSPACE) {
        if (state.command_len)
            state.command[--state.command_len] = 0;
        return;
    }
    if (e.ascii >= 32 && e.ascii < 127 && state.command_len + 1 < sizeof(state.command)) {
        state.command[state.command_len++] = (char)e.ascii;
        state.command[state.command_len] = 0;
    }
}
void handle_mouse(const mouse_event_t &e) {
    int sw = (int)graphics_width(), sh = (int)graphics_height();
    state.pointer_x += e.dx;
    state.pointer_y += e.dy;
    if (state.pointer_x < 0)
        state.pointer_x = 0;
    if (state.pointer_y < 0)
        state.pointer_y = 0;
    if (state.pointer_x >= sw)
        state.pointer_x = sw - 1;
    if (state.pointer_y >= sh)
        state.pointer_y = sh - 1;
    if (e.dx || e.dy)
        state.redraw_windows = true;
    if (!state.pointer_logged && (e.dx || e.dy)) {
        state.pointer_logged = true;
        log_write(LOG_INFO, "GUI pointer moved");
    }
    bool down = e.buttons & 1;
    bool right = e.buttons & 2;
    if (state.dragging && down && state.focused >= 0) {
        Window &w = state.windows[state.focused];
        w.x = state.pointer_x - state.drag_dx;
        w.y = state.pointer_y - state.drag_dy;
        if (w.x < 0)
            w.x = 0;
        if (w.y < 0)
            w.y = 0;
        if (w.x + w.w > sw)
            w.x = sw - w.w;
        if (w.y + w.h > sh - taskbar_h)
            w.y = sh - taskbar_h - w.h;
        state.redraw_windows = true;
    }
    if (state.resizing && down && state.focused >= 0) {
        Window &w = state.windows[state.focused];
        w.w = state.pointer_x - w.x;
        w.h = state.pointer_y - w.y;
        if (w.w < 260)
            w.w = 260;
        if (w.h < 150)
            w.h = 150;
        if (w.x + w.w > sw)
            w.w = sw - w.x;
        if (w.y + w.h > sh - taskbar_h)
            w.h = sh - taskbar_h - w.y;
        state.redraw_windows = true;
    }
    if (down && !state.left_down) {
        if (state.context_open) {
            int target = state.context_window;
            if (target == -2 && inside(state.pointer_x, state.pointer_y, state.context_x,
                                       state.context_y, 176, 34)) {
                state.start_open = true;
                state.context_open = false;
                log_write(LOG_INFO, "GUI_START_MENU_OPENED");
            } else if (target >= 0 && inside(state.pointer_x, state.pointer_y, state.context_x,
                                             state.context_y, 176, 34)) {
                toggle_maximize(target);
                state.context_open = false;
            } else if (target >= 0 && inside(state.pointer_x, state.pointer_y, state.context_x,
                                             state.context_y + 34, 176, 34)) {
                close_window(target);
                state.context_open = false;
            } else {
                state.context_open = false;
            }
            state.redraw_windows = true;
        } else if (state.pointer_y >= sh - taskbar_h) {
            if (state.pointer_x < 60) {
                state.start_open = !state.start_open;
                state.redraw_windows = true;
            } else if (state.pointer_x >= 142 && state.pointer_x < 142 + state.count * 43) {
                int item = (state.pointer_x - 142) / 43;
                if (item < state.count) {
                    int target = state.order[item];
                    if (state.focused == target && !state.windows[target].minimized)
                        state.windows[target].minimized = true;
                    else
                        focus(target);
                    state.redraw_windows = true;
                }
            }
        } else if (state.start_open &&
                   inside(state.pointer_x, state.pointer_y, start_x,
                          sh - taskbar_h - start_h - start_gap, start_w, start_h)) {
            int a = (state.pointer_y - (sh - taskbar_h - start_h - start_gap + 55)) / 39;
            if (state.pointer_x < start_x + 220 && a >= 0 && a < app_count)
                open_app((App)a);
        } else {
            bool hit = false;
            for (int n = state.count - 1; n >= 0; n--) {
                int i = state.order[n];
                Window &w = state.windows[i];
                if (!w.visible || w.minimized)
                    continue;
                if (inside(state.pointer_x, state.pointer_y, w.x, w.y, w.w, w.h)) {
                    focus(i);
                    hit = true;
                    if (inside(state.pointer_x, state.pointer_y, w.x + w.w - 29, w.y + 5, 25, 25))
                        close_window(i);
                    else if (inside(state.pointer_x, state.pointer_y, w.x + w.w - 57, w.y + 5, 24,
                                    25))
                        toggle_maximize(i);
                    else if (inside(state.pointer_x, state.pointer_y, w.x + w.w - 14,
                                    w.y + w.h - 14, 14, 14))
                        state.resizing = true;
                    else if (w.maximized &&
                             inside(state.pointer_x, state.pointer_y, w.x, w.y, w.w, title_h)) {
                        toggle_maximize(i);
                        state.drag_dx = w.w / 2;
                        state.drag_dy = title_h / 2;
                        state.dragging = true;
                    } else if (inside(state.pointer_x, state.pointer_y, w.x, w.y, w.w, title_h)) {
                        state.drag_dx = state.pointer_x - w.x;
                        state.drag_dy = state.pointer_y - w.y;
                        state.dragging = true;
                        log_write(LOG_INFO, "GUI_WINDOW_DRAG_STARTED");
                    } else if (w.app == settings &&
                               inside(state.pointer_x, state.pointer_y, w.x + 15,
                                      w.y + title_h + 10, w.w - 30, 54)) {
                        size_t zone = 0;
                        while (zone + 1 < sizeof(timezones) / sizeof(timezones[0]) &&
                               strcmp(timezone_current(), timezones[zone]))
                            zone++;
                        (void)timezone_set(
                            timezones[(zone + 1) % (sizeof(timezones) / sizeof(timezones[0]))]);
                        state.redraw_windows = true;
                    } else if (w.app == settings &&
                               inside(state.pointer_x, state.pointer_y, w.x + 15,
                                      w.y + title_h + 78, w.w - 30, 44)) {
                        state.classic_theme = !state.classic_theme;
                        state.redraw_windows = true;
                    }
                    break;
                }
            }
            if (!hit) {
                for (int a = 0; a < app_count; a++)
                    if (inside(state.pointer_x, state.pointer_y, 12, 24 + a * 94, 82, 78)) {
                        open_app((App)a);
                        break;
                    }
            }
        }
    }
    if (right && !state.right_down && !state.context_open) {
        state.start_open = false;
        state.dragging = false;
        state.resizing = false;
        state.context_x = state.pointer_x;
        state.context_y = state.pointer_y;
        if (state.context_x + 176 > sw)
            state.context_x = sw - 176;
        if (state.context_y + 68 > sh - taskbar_h)
            state.context_y = sh - taskbar_h - 68;
        if (state.context_x < 0)
            state.context_x = 0;
        if (state.context_y < 0)
            state.context_y = 0;
        state.context_window = -1;
        for (int n = state.count - 1; n >= 0; n--) {
            if (state.context_window >= 0)
                break;
            int index = state.order[n];
            Window &w = state.windows[index];
            if (w.visible && !w.minimized &&
                inside(state.pointer_x, state.pointer_y, w.x, w.y, w.w, w.h)) {
                state.context_window = index;
                focus(index);
                break;
            }
        }
        if (state.context_window < 0 && state.pointer_y < sh - taskbar_h) {
            state.context_open = true;
            state.context_window = -2;
            state.redraw_windows = true;
            log_write(LOG_INFO, "GUI desktop context menu opened");
        } else if (state.context_window >= 0) {
            state.context_open = true;
            state.redraw_windows = true;
            log_write(LOG_INFO, "GUI context menu opened");
        }
    }
    if (!down) {
        if (state.dragging)
            log_write(LOG_INFO, "GUI_WINDOW_DRAG_COMPLETE");
        state.dragging = false;
        state.resizing = false;
        state.taskbar_blur_valid = false;
    }
    state.left_down = down;
    state.right_down = right;
}
} // namespace

extern "C" void desktop_init(void) {
    state = {};
    state.focused = -1;
    state.pointer_x = (int)graphics_width() / 2;
    state.pointer_y = (int)graphics_height() / 2;
    (void)graphics_load_font("/usr/share/desktopos/assets/fonts/font-8x16.psf");
    (void)graphics_load_texture("/usr/share/desktopos/assets/graphics/wallpaper.rgba",
                                &state.wallpaper);
    if (state.wallpaper.pixels &&
        graphics_surface_init(&wallpaper_surface, wallpaper_cache, (uint32_t)graphics_width(),
                              (uint32_t)graphics_height(),
                              (uint32_t)graphics_width() * sizeof(uint32_t))) {
        graphics_surface_clear(&wallpaper_surface, 0x102b4dff);
        graphics_surface_draw_texture(&wallpaper_surface, &state.wallpaper,
                                      {0, 0, (int32_t)graphics_width(), (int32_t)graphics_height()},
                                      255);
    }
    (void)graphics_load_texture("/usr/share/desktopos/assets/graphics/ui-glass-taskbar.rgba",
                                &state.taskbar);
    (void)graphics_load_texture("/usr/share/desktopos/assets/graphics/cursor-default.rgba",
                                &state.cursor);
    for (int i = 0; i < app_count; i++)
        (void)graphics_load_texture(registry[i].icon, &state.icons[i]);
    (void)timezone_set("UTC");
    for (int i = 0; i < app_count; i++)
        open_app((App)i);
    for (int i = 0; i < app_count; i++)
        if (i != about)
            state.windows[app_window((App)i)].minimized = true;
    if (app_window(about) >= 0) {
        Window &welcome = state.windows[app_window(about)];
        welcome.x = (int)graphics_width() / 6;
        welcome.y = (int)graphics_height() / 6;
        focus(app_window(about));
    }
    draw_clock();
    render();
}
extern "C" void desktop_task(void *unused) {
    (void)unused;
    log_write(LOG_INFO, "DesktopOS v0.3.0 desktop shell started");
    state.perf_enabled = true;
    for (;;) {
        input_process();
        input_log_irq_progress();
        keyboard_event_t key;
        bool changed = false;
        while (keyboard_event_pop(&key)) {
            handle_key(key);
            changed = true;
        }
        input_sync_keyboard_leds();
        mouse_event_t mouse;
        while (mouse_event_pop(&mouse)) {
            handle_mouse(mouse);
            changed = true;
        }
        if (state.perf_enabled) {
            changed = true;
        }
        bool clock_refresh = false;
        if (scheduler_ticks() - state.last_clock >= 100) {
            state.last_clock = scheduler_ticks();
            draw_clock();
            clock_refresh = true;
            changed = true;
        }
        if (changed)
            render(clock_refresh);
        __asm__ volatile("sti; hlt");
    }
}
