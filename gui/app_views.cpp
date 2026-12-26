#include "app_views.h"
#include "user_app_view.h"
extern "C" {
#include "vfs.h"
#include <kernel/apps.h>
#include <kernel/config.h>
#include <kernel/graphics.h>
#include <kernel/log.h>
#include <kernel/string.h>
}

namespace {
using namespace desktopos::gui;
constexpr int title_height = 34;
constexpr uint32_t ink = 0x14263d;
using draw_fn = void (*)(const gui_app_view &);

void draw_explorer(const gui_app_view &view) {
    const app_registry_t *registry = app_registry_get();
    const vfs_node_t *directory = vfs_lookup("/usr/share/desktopos/assets");
    draw_string_transparent(view.x + 16, view.y + title_height + 12,
                            "Installed apps (manifest):", ink);
    int y = view.y + title_height + 34;
    if (registry) {
        char lines[APP_MANIFEST_MAX_APPS][96];
        const char *items[APP_MANIFEST_MAX_APPS];
        size_t item_count = 0;
        for (size_t i = 0; i < registry->count && y < view.y + view.height - 150; i++, y += 18) {
            const app_manifest_entry_t &entry = registry->entries[i];
            if (!entry.id[0])
                continue;
            ksnprintf(lines[item_count], sizeof(lines[item_count]), "%s  [%s]", entry.name,
                      entry.category);
            items[item_count] = lines[item_count];
            item_count++;
        }
        if (view.explorer_apps) {
            list_widget_set_bounds(view.explorer_apps, {view.x + 20, view.y + title_height + 34,
                                                        view.width - 40, (int)item_count * 18});
            (void)list_widget_set_items(view.explorer_apps, items, item_count);
            list_widget_draw(view.explorer_apps, ink, 0x8ebbe0);
        }
    }
    draw_string_transparent(view.x + 16, y + 4, "Initramfs assets:", ink);
    y += 24;
    if (directory && directory->children) {
        for (const vfs_node_t *node = directory->children; node && y < view.y + view.height - 16;
             node = node->next, y += 20) {
            draw_string_transparent(view.x + 20, y, node->name, ink);
            if (node->type == VFS_DIRECTORY)
                draw_string_transparent(view.x + 8, y, "[D]", 0x287ecb);
        }
    } else {
        draw_string_transparent(view.x + 20, y, "No entries available", ink);
    }
}

void draw_terminal(const gui_app_view &view) {
    draw_rect(view.x + 10, view.y + title_height + 10, view.width - 20,
              view.height - title_height - 20, 0x101923);
    int y = view.y + title_height + 22;
    for (size_t i = 0; i < view.terminal_line_count; i++) {
        if (view.terminal_lines[i]) {
            draw_string_transparent(view.x + 18, y, view.terminal_lines[i], 0xb8f2c2);
            y += 18;
        }
    }
    if (view.terminal_input) {
        text_field_set_bounds(view.terminal_input,
                              {view.x + 10, view.y + view.height - 38, view.width - 20, 26});
        text_field_draw(view.terminal_input, "> ");
    }
}

void draw_settings(const gui_app_view &view) {
    if (view.settings_buttons) {
        ButtonWidget &timezone = view.settings_buttons[0];
        ButtonWidget &theme = view.settings_buttons[1];
        button_widget_set_bounds(&timezone,
                                 {view.x + 15, view.y + title_height + 10, view.width - 30, 54});
        button_widget_set_bounds(&theme,
                                 {view.x + 15, view.y + title_height + 78, view.width - 30, 44});
        button_widget_set_label(&theme, view.classic_theme ? "THEME: CLASSIC (CLICK FOR AERO)"
                                                           : "THEME: AERO (CLICK FOR CLASSIC)");
        button_widget_draw(&timezone, view.classic_theme);
        button_widget_draw(&theme, view.classic_theme);
        draw_string_transparent(view.x + 18, view.y + title_height + 20,
                                "Timezone (click to cycle):", ink);
        draw_string_transparent(view.x + 30, view.y + title_height + 42, view.timezone, ink);
    }
    draw_string_transparent(view.x + 18, view.y + title_height + 144,
                            "Changes are temporary until shutdown.", ink);
}

void draw_about(const gui_app_view &view) {
    draw_string_transparent(view.x + 20, view.y + title_height + 28, "DesktopOS " DESKTOPOS_VERSION,
                            ink);
    draw_string_transparent(view.x + 20, view.y + title_height + 58,
                            "A small x86_64 Limine-based desktop OS.", ink);
    draw_string_transparent(view.x + 20, view.y + title_height + 88,
                            "Built with AssetForge generated artwork.", ink);
}

void draw_system_info(const gui_app_view &view) {
    char line[64];
    ksnprintf(line, sizeof(line), "Architecture: x86_64");
    draw_string_transparent(view.x + 18, view.y + title_height + 20, line, ink);
    ksnprintf(line, sizeof(line), "Uptime ticks: %llu", (unsigned long long)view.uptime_ticks);
    draw_string_transparent(view.x + 18, view.y + title_height + 48, line, ink);
    ksnprintf(line, sizeof(line), "Framebuffer: %ux%u", view.framebuffer_width,
              view.framebuffer_height);
    draw_string_transparent(view.x + 18, view.y + title_height + 76, line, ink);
    draw_string_transparent(view.x + 18, view.y + title_height + 104, "Input: PS/2 Set 2", ink);
}

struct app_view_registration {
    const char *id;
    draw_fn draw;
};
constexpr app_view_registration registrations[] = {
    {"explorer", draw_explorer}, {"terminal", draw_terminal},       {"settings", draw_settings},
    {"about", draw_about},       {"system-info", draw_system_info},
};
} // namespace

void gui_draw_app_view(const gui_app_view *view) {
    if (!view || !view->id)
        return;
    if (view->user_app_running) {
        (void)gui_draw_user_app_frame(view);
        return;
    }
    if (gui_draw_user_app_frame(view))
        return;
    for (const auto &registration : registrations) {
        if (!strcmp(view->id, registration.id)) {
            registration.draw(*view);
            return;
        }
    }
}
