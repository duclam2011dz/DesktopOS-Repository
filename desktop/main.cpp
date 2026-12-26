#include "../apps/terminal.h"
#include "../gui/app_views.h"
#include "../gui/controls/context_menu.h"
#include "../gui/desktop_icons.h"
#include "../gui/desktop_input.h"
#include "../gui/desktop_shell.h"
#include "../gui/event_dispatcher.h"
#include "../gui/start_menu.h"
#include "../gui/taskbar.h"
#include "../gui/taskbar_clock.h"
#include "../gui/widgets/button.h"
#include "../gui/widgets/list.h"
#include "../gui/widgets/text_field.h"
#include "../gui/window_manager.h"
#include "../gui/window_renderer.h"
#include <stdint.h>
extern "C" {
#include "vfs.h"
#include <kernel/apps.h>
#include <kernel/config.h>
#include <kernel/desktop.h>
#include <kernel/graphics.h>
#include <kernel/input.h>
#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/process.h>
#include <kernel/scheduler.h>
#include <kernel/string.h>
#include <kernel/time.h>
}

namespace {
constexpr int taskbar_h = 52, title_h = 34;
constexpr uint32_t max_surface_width = 1920, max_surface_height = 1080;
constexpr uint32_t blur_width = 960, blur_height = 32;
using App = uint8_t;
constexpr const char *timezones[] = {"UTC", "America/New_York", "Europe/London", "Asia/Ho_Chi_Minh",
                                     "Asia/Tokyo"};
const app_registry_t *apps;
size_t app_total() { return apps ? apps->count : 0; }
App app_by_id(const char *id) {
    if (apps)
        for (size_t i = 0; i < apps->count; i++)
            if (!strcmp(apps->entries[i].id, id))
                return (App)i;
    return UINT8_MAX;
}
bool app_is(App app, const char *id) {
    return apps && app < apps->count && !strcmp(apps->entries[app].id, id);
}
const app_manifest_entry_t *app_entry(App app) {
    return apps && app < apps->count ? &apps->entries[app] : 0;
}
const char *app_name(App app) {
    const app_manifest_entry_t *entry = app_entry(app);
    return entry ? entry->name : "Application";
}
const char *app_icon(App app) {
    const app_manifest_entry_t *entry = app_entry(app);
    return entry ? entry->icon : "";
}
using Window = desktopos::gui::Window;
struct Desktop {
    desktopos::gui::WindowManager window_manager;
    graphics_texture_t wallpaper, taskbar, icons[APP_MANIFEST_MAX_APPS], cursor;
    desktopos::gui::ButtonWidget settings_buttons[2];
    desktopos::gui::ListWidget explorer_apps;
    desktopos::gui::TextFieldWidget terminal_input;
    desktopos::gui::DesktopInputState input;
    desktopos::gui::StartMenu start_menu;
    bool classic_theme;
    desktopos::gui::ContextMenu context_menu;
    App selected;
    char terminal_command_line[96], output[8][96];
    uint64_t last_clock;
    desktopos::gui::TaskbarClock clock;
    uint32_t perf_frames;
    uint64_t perf_cycles;
    bool perf_enabled;
    bool taskbar_blur_valid;
    bool user_apps_ready;
    desktopos::gui::DesktopShellSceneState scene;
} state{};
uint32_t wallpaper_cache[max_surface_width * max_surface_height];
uint32_t blur_pixels[blur_width * blur_height];
uint32_t blur_work[blur_width * blur_height];
graphics_surface_t wallpaper_surface{};
graphics_surface_t blur_surface{};

desktopos::gui::DesktopInput make_desktop_input();
void terminal_command();

void timezone_button_action(void *) {
    size_t zone = 0;
    while (zone + 1 < sizeof(timezones) / sizeof(timezones[0]) &&
           strcmp(timezone_current(), timezones[zone]))
        zone++;
    (void)timezone_set(timezones[(zone + 1) % (sizeof(timezones) / sizeof(timezones[0]))]);
    state.scene.redraw_windows = true;
}

void theme_button_action(void *context) {
    auto *desktop = (Desktop *)context;
    if (!desktop)
        return;
    desktop->classic_theme = !desktop->classic_theme;
    desktop->taskbar_blur_valid = false;
    desktop->scene.redraw_windows = true;
}

void dispatch_keyboard_event(void *, const keyboard_event_t *event) {
    const int focused = state.window_manager.focused;
    if (event && focused >= 0 && focused < desktopos::gui::max_windows) {
        const uint8_t app = state.window_manager.windows[focused].app;
        const desktopos_event_t delivered = {DESKTOPOS_EVENT_KEYBOARD, (int32_t)event->key,
                                             event->ascii, event->modifiers, event->pressed};
        (void)process_event_push(app, &delivered);
    }
    auto input = make_desktop_input();
    desktopos::gui::desktop_input_handle_key(&input, event);
}
void dispatch_mouse_event(void *, const mouse_event_t *event) {
    const int focused = state.window_manager.focused;
    if (event && focused >= 0 && focused < desktopos::gui::max_windows) {
        const uint8_t app = state.window_manager.windows[focused].app;
        const desktopos_event_t delivered = {DESKTOPOS_EVENT_MOUSE, event->dx, event->dy,
                                             event->buttons, 0};
        (void)process_event_push(app, &delivered);
    }
    auto input = make_desktop_input();
    desktopos::gui::desktop_input_handle_mouse(&input, event, (int)graphics_width(),
                                               (int)graphics_height());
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
    uint32_t low_width = (uint32_t)(width + 1) / 2;
    uint32_t low_height = (taskbar_h + 1) / 2;
    if (low_width > blur_width || low_height > blur_height ||
        !graphics_surface_init(&blur_surface, blur_pixels, low_width, low_height,
                               low_width * sizeof(uint32_t)))
        return;
    if (!state.taskbar_blur_valid) {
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
        state.taskbar_blur_valid = true;
    }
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
}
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
void terminal_write_line(void *, const char *line) { output_line(line); }
void terminal_list_root(void *, desktopos::apps::TerminalEmitLine emit, void *context) {
    const vfs_node_t *root = vfs_root();
    for (const vfs_node_t *node = root ? root->children : nullptr; node; node = node->next)
        emit(context, node->name);
}
bool terminal_read_file(void *, const char *path, char *buffer, size_t capacity,
                        size_t *read_size) {
    const vfs_node_t *node = vfs_lookup(path);
    return node && node->type == VFS_FILE && vfs_read(node, 0, buffer, capacity, read_size) == K_OK;
}
void terminal_memory_stats(void *, uint64_t *total_pages, uint64_t *free_pages,
                           uint64_t *heap_used) {
    memory_stats(total_pages, free_pages, heap_used);
}
uint64_t terminal_uptime_ticks(void *) { return scheduler_ticks(); }
void terminal_log_command(void *, const char *command, size_t) {
    klogf(LOG_INFO, "Terminal command: %s", command);
}
int app_window(App app) { return desktopos::gui::window_manager_find(&state.window_manager, app); }
void focus(int index) {
    if (desktopos::gui::window_manager_focus(&state.window_manager, index)) {
        desktopos::gui::text_field_set_focus(
            &state.terminal_input,
            index >= 0 && app_is(state.window_manager.windows[index].app, "terminal"));
        state.scene.redraw_windows = true;
    }
}
void open_app(App app) {
    const app_manifest_entry_t *entry = app_entry(app);
    if (!entry)
        return;
    int slot = desktopos::gui::window_manager_open(&state.window_manager, app, entry->id,
                                                   (int)graphics_width(), (int)graphics_height(),
                                                   taskbar_h);
    if (slot < 0) {
        log_write(LOG_WARN, "GUI window limit reached");
        return;
    }
    desktopos::gui::text_field_set_focus(&state.terminal_input, app_is(app, "terminal"));
    state.scene.redraw_windows = true;
    desktopos::gui::start_menu_close(&state.start_menu);
    if (state.user_apps_ready && vfs_lookup(entry->executable) && !process_app_running(app) &&
        !app_launch_entry(entry, nullptr))
        log_write(LOG_WARN, "Manifest user application could not be launched");
    if (app_is(app, "terminal") && state.output[0][0] == 0)
        output_line("DesktopOS terminal. Type help.");
    klogf(LOG_INFO, "GUI application opened: %s", app_name(app));
}
void taskbar_open_start(void *context) {
    auto *desktop = (Desktop *)context;
    if (!desktop)
        return;
    desktopos::gui::start_menu_toggle(&desktop->start_menu);
    log_write(LOG_INFO, desktopos::gui::start_menu_is_open(&desktop->start_menu)
                            ? "GUI_START_MENU_OPENED"
                            : "GUI_START_MENU_CLOSED");
    desktop->scene.redraw_windows = true;
}
void taskbar_activate_window(void *context, int target) {
    auto *desktop = (Desktop *)context;
    if (!desktop || target < 0 || target >= desktopos::gui::max_windows)
        return;
    if (desktop->window_manager.focused == target &&
        !desktop->window_manager.windows[target].minimized)
        desktop->window_manager.windows[target].minimized = true;
    else
        focus(target);
    desktop->scene.redraw_windows = true;
}
void close_window(int index) {
    if (index >= 0 && index < desktopos::gui::max_windows &&
        state.window_manager.windows[index].visible) {
        const desktopos_event_t closed = {DESKTOPOS_EVENT_WINDOW_CLOSED, 0, 0, 0, 0};
        (void)process_event_push(state.window_manager.windows[index].app, &closed);
    }
    if (desktopos::gui::window_manager_close(&state.window_manager, index)) {
        int focused = state.window_manager.focused;
        desktopos::gui::text_field_set_focus(
            &state.terminal_input,
            focused >= 0 && app_is(state.window_manager.windows[focused].app, "terminal"));
        state.scene.redraw_windows = true;
    }
}
void toggle_maximize(int index) {
    if (desktopos::gui::window_manager_toggle_maximize(&state.window_manager, index,
                                                       (int)graphics_width(),
                                                       (int)graphics_height(), taskbar_h)) {
        state.scene.redraw_windows = true;
        log_write(LOG_INFO, "GUI window maximized or restored");
    }
}
void draw_window(Window &w, int index) {
    const char *lines[8];
    desktopos_gui_command_t user_commands[DESKTOPOS_GUI_MAX_COMMANDS]{};
    size_t user_command_count =
        process_gui_frame_copy(w.app, user_commands, DESKTOPOS_GUI_MAX_COMMANDS);
    for (size_t i = 0; i < 8; i++)
        lines[i] = state.output[i][0] ? state.output[i] : nullptr;
    const gui_app_view view{
        .id = app_entry(w.app) ? app_entry(w.app)->id : nullptr,
        .x = w.x,
        .y = w.y,
        .width = w.w,
        .height = w.h,
        .timezone = timezone_current(),
        .classic_theme = state.classic_theme,
        .terminal_lines = lines,
        .terminal_line_count = 8,
        .uptime_ticks = scheduler_ticks(),
        .framebuffer_width = (uint32_t)graphics_width(),
        .framebuffer_height = (uint32_t)graphics_height(),
        .settings_buttons = state.settings_buttons,
        .terminal_input = &state.terminal_input,
        .explorer_apps = &state.explorer_apps,
        .user_commands = user_commands,
        .user_command_count = user_command_count,
        .user_app_running = process_app_running(w.app),
    };
    desktopos::gui::window_renderer_draw(&view, app_name(w.app), &state.icons[w.app],
                                         state.window_manager.focused == index,
                                         state.classic_theme);
}
void shell_restore_background(void *, graphics_surface_t *canvas, graphics_rect_t bounds) {
    restore_background(canvas, bounds);
}
void shell_draw_window(void *, Window &window, int index) { draw_window(window, index); }
void shell_draw_taskbar_backdrop(void *, graphics_surface_t *canvas, int width, int y) {
    blur_taskbar(canvas, width, y);
}
void render(bool clock_refresh = false) {
    uint64_t frame_begin = state.perf_enabled ? read_tsc() : 0;
    desktopos::gui::DesktopShellScene scene = {
        .state = &state.scene,
        .apps = apps,
        .window_manager = &state.window_manager,
        .icons = state.icons,
        .icon_capacity = APP_MANIFEST_MAX_APPS,
        .taskbar_texture = &state.taskbar,
        .cursor = &state.cursor,
        .start_menu = &state.start_menu,
        .context_menu = &state.context_menu,
        .clock = &state.clock,
        .pointer_x = state.input.pointer_x,
        .pointer_y = state.input.pointer_y,
        .taskbar_height = taskbar_h,
        .classic_theme = state.classic_theme,
        .render_context = &state,
        .restore_background = shell_restore_background,
        .draw_window = shell_draw_window,
        .draw_taskbar_backdrop = shell_draw_taskbar_backdrop,
    };
    const bool first_frame = desktopos::gui::desktop_shell_render(&scene, clock_refresh);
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
    const desktopos::apps::TerminalServices services = {nullptr,
                                                        terminal_write_line,
                                                        terminal_list_root,
                                                        terminal_read_file,
                                                        terminal_memory_stats,
                                                        terminal_uptime_ticks,
                                                        terminal_log_command,
                                                        DESKTOPOS_VERSION};
    desktopos::apps::terminal_execute(state.terminal_input.buffer, state.terminal_input.length,
                                      &services);
    state.terminal_input.length = 0;
    if (state.terminal_input.buffer && state.terminal_input.capacity)
        state.terminal_input.buffer[0] = 0;
}
void input_open_app(void *, uint8_t app) { open_app((App)app); }
void input_focus_window(void *, int index) { focus(index); }
void input_close_window(void *, int index) { close_window(index); }
void input_toggle_maximize(void *, int index) { toggle_maximize(index); }
void input_submit_terminal(void *) { terminal_command(); }
void input_log(void *, const char *message) { log_write(LOG_INFO, message); }
desktopos::gui::DesktopInput make_desktop_input() {
    const desktopos::gui::TaskbarClickHandlers taskbar = {&state, taskbar_open_start,
                                                          taskbar_activate_window};
    const desktopos::gui::DesktopInputCallbacks callbacks = {&state,
                                                             input_open_app,
                                                             input_focus_window,
                                                             input_close_window,
                                                             input_toggle_maximize,
                                                             input_submit_terminal,
                                                             input_log,
                                                             taskbar};
    return {&state.input,
            &state.window_manager,
            apps,
            &state.start_menu,
            &state.context_menu,
            state.settings_buttons,
            &state.terminal_input,
            &state.scene.redraw_windows,
            &state.taskbar_blur_valid,
            taskbar_h,
            title_h,
            callbacks};
}

} // namespace

extern "C" void desktop_init(void) {
    state = {};
    desktopos::gui::context_menu_init(&state.context_menu);
    desktopos::gui::start_menu_init(&state.start_menu);
    desktopos::gui::text_field_init(&state.terminal_input, "terminal-command", {},
                                    state.terminal_command_line,
                                    sizeof(state.terminal_command_line));
    desktopos::gui::button_widget_init(&state.settings_buttons[0], "timezone", nullptr, {},
                                       timezone_button_action, &state);
    desktopos::gui::button_widget_init(&state.settings_buttons[1], "theme", "THEME: AERO", {},
                                       theme_button_action, &state);
    desktopos::gui::list_widget_init(&state.explorer_apps, "explorer-apps", {}, 18);
    desktopos::gui::window_manager_init(&state.window_manager);
    (void)app_registry_init();
    apps = app_registry_get();
    state.input.pointer_x = (int)graphics_width() / 2;
    state.input.pointer_y = (int)graphics_height() / 2;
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
    for (size_t i = 0; i < app_total(); i++)
        (void)graphics_load_texture(app_icon((App)i), &state.icons[i]);
    (void)timezone_set("UTC");
    for (size_t i = 0; i < app_total(); i++)
        open_app((App)i);
    for (size_t i = 0; i < app_total(); i++)
        if (!app_entry((App)i)->autostart)
            state.window_manager.windows[app_window((App)i)].minimized = true;
    App about_app = app_by_id("about");
    if (about_app != UINT8_MAX && app_window(about_app) >= 0) {
        Window &welcome = state.window_manager.windows[app_window(about_app)];
        welcome.x = (int)graphics_width() / 6;
        welcome.y = (int)graphics_height() / 6;
        focus(app_window(about_app));
    }
    desktopos::gui::taskbar_clock_update(&state.clock);
    render();
}
extern "C" void desktop_task(void *unused) {
    (void)unused;
    log_write(LOG_INFO, "DesktopOS v0.3.0 desktop shell started");
    state.user_apps_ready = true;
    const app_registry_t *registry = app_registry_get();
#ifndef DESKTOPOS_USER_TEST
    if (registry) {
        for (size_t i = 0; i < registry->count && i < APP_MANIFEST_MAX_APPS; i++)
            if (registry->entries[i].autostart && vfs_lookup(registry->entries[i].executable))
                (void)app_launch_entry(&registry->entries[i], 0);
    }
#else
    (void)registry;
#endif
    state.perf_enabled = true;
    const desktopos::gui::EventHandlers handlers = {nullptr, dispatch_keyboard_event,
                                                    dispatch_mouse_event};
    for (;;) {
        bool changed = desktopos::gui::dispatch_kernel_input(&handlers);
        if (process_gui_frame_pending()) {
            // A submitted userspace frame changes the contents of its window even
            // when the pointer and window geometry are stationary.  Propagate that
            // dirty state into the scene renderer so it restores and redraws the
            // complete window body on this pass.
            state.scene.redraw_windows = true;
            changed = true;
        }
        if (state.perf_enabled) {
            changed = true;
        }
        bool clock_refresh = false;
        if (scheduler_ticks() - state.last_clock >= 100) {
            state.last_clock = scheduler_ticks();
            desktopos::gui::taskbar_clock_update(&state.clock);
            clock_refresh = true;
            changed = true;
        }
        if (changed)
            render(clock_refresh);
        __asm__ volatile("sti; hlt");
    }
}
