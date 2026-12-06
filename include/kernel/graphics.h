#ifndef DESKTOPOS_GRAPHICS_H
#define DESKTOPOS_GRAPHICS_H
#include <kernel/types.h>
typedef struct {
    int32_t x, y, width, height;
} graphics_rect_t;
typedef struct {
    uint8_t *pixels;
    uint32_t width, height, stride;
    graphics_rect_t clip;
} graphics_surface_t;
typedef struct {
    const uint8_t *pixels;
    uint32_t width, height, stride;
} graphics_texture_t;

bool graphics_surface_init(graphics_surface_t *surface, void *pixels, uint32_t width,
                           uint32_t height, uint32_t stride);
bool graphics_texture_open(graphics_texture_t *texture, const void *data, size_t size);
void graphics_surface_set_clip(graphics_surface_t *surface, graphics_rect_t clip);
void graphics_surface_clear(graphics_surface_t *surface, uint32_t rgba);
void graphics_surface_fill(graphics_surface_t *surface, graphics_rect_t rect, uint32_t rgba);
void graphics_surface_fill_rounded(graphics_surface_t *surface, graphics_rect_t rect,
                                   uint32_t radius, uint32_t rgba);
void graphics_surface_gradient(graphics_surface_t *surface, graphics_rect_t rect, uint32_t top,
                               uint32_t bottom);
void graphics_surface_draw_texture(graphics_surface_t *surface, const graphics_texture_t *texture,
                                   graphics_rect_t destination, uint8_t opacity);
bool graphics_surface_blur_gaussian(graphics_surface_t *surface, graphics_rect_t rect,
                                    uint32_t radius, uint32_t *scratch, size_t scratch_pixels);
bool graphics_surface_drop_shadow(graphics_surface_t *surface, graphics_surface_t *scratch,
                                  graphics_rect_t rect, uint32_t radius, uint32_t blur_radius,
                                  uint32_t rgba, uint32_t *workspace, size_t workspace_pixels);
void graphics_dirty_reset(uint32_t width, uint32_t height);
void graphics_invalidate(graphics_rect_t rect);
size_t graphics_take_dirty(graphics_rect_t *rects, size_t capacity, bool *full_screen);
void graphics_init(void *address, uint64_t width, uint64_t height, uint64_t pitch, uint16_t bpp,
                   uint8_t model, uint8_t rs, uint8_t rshift, uint8_t gs, uint8_t gshift,
                   uint8_t bs, uint8_t bshift);
void graphics_present(void);
graphics_surface_t *graphics_framebuffer_surface(void);
bool graphics_load_texture(const char *vfs_path, graphics_texture_t *texture);
bool graphics_load_font(const char *vfs_path);
void graphics_draw_texture(const graphics_texture_t *texture, graphics_rect_t destination);
void graphics_clear(uint32_t color);
void put_pixel(int x, int y, uint32_t color);
void draw_rect(int x, int y, int w, int h, uint32_t color);
void draw_line(int x0, int y0, int x1, int y1, uint32_t color);
void draw_circle(int cx, int cy, int radius, uint32_t color);
void draw_bitmap(int x, int y, int w, int h, const uint32_t *pixels);
void draw_char(int x, int y, char ch, uint32_t fg, uint32_t bg);
void draw_string(int x, int y, const char *s, uint32_t fg, uint32_t bg);
void draw_string_transparent(int x, int y, const char *s, uint32_t fg);
void graphics_emergency_text(const char *s, uint32_t color);
uint64_t graphics_width(void);
uint64_t graphics_height(void);
#endif
