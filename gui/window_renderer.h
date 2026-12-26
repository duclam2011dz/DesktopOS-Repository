#ifndef DESKTOPOS_GUI_WINDOW_RENDERER_H
#define DESKTOPOS_GUI_WINDOW_RENDERER_H

#include "app_views.h"
extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
void window_renderer_draw(const gui_app_view *view, const char *title,
                          const graphics_texture_t *icon, bool focused, bool classic_theme);
}

#endif
