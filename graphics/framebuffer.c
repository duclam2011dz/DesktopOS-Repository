#include "vfs.h"
#include <kernel/graphics.h>
#include <kernel/log.h>
#include <kernel/string.h>

#define FB_MAX_W 1920
#define FB_MAX_H 1080
static uint32_t backbuffer[FB_MAX_W * FB_MAX_H] ALIGNED(64);
static graphics_surface_t canvas;
static volatile uint8_t *fb;
static uint64_t width, height, pitch;
static uint16_t bpp;
static uint8_t model, rs, rshift, gs, gshift, bs, bshift;
extern const uint8_t terminus_psf_start[], terminus_psf_end[];
static const uint8_t *runtime_font;
static size_t runtime_font_size;

static uint32_t rgba_from_rgb(uint32_t color) {
    return (((color >> 16) & 255) << 24) | (((color >> 8) & 255) << 16) | ((color & 255) << 8) |
           255;
}

static uint32_t pixel_from_rgb(uint32_t color) {
    return ((color & 0xff) << 16) | (color & 0xff00) | ((color >> 16) & 0xff) | 0xff000000;
}

static uint32_t pixel_format(uint32_t rgba) {
    uint32_t r = rgba & 255, g = (rgba >> 8) & 255, b = (rgba >> 16) & 255;
    return ((r >> (8 - rs)) << rshift) | ((g >> (8 - gs)) << gshift) | ((b >> (8 - bs)) << bshift);
}

void graphics_init(void *address, uint64_t w, uint64_t h, uint64_t p, uint16_t bits, uint8_t m,
                   uint8_t red_size, uint8_t red_shift, uint8_t green_size, uint8_t green_shift,
                   uint8_t blue_size, uint8_t blue_shift) {
    if (!address || !w || !h || w > FB_MAX_W || h > FB_MAX_H || bits != 32 || m != 1 || p < w * 4 ||
        red_size == 0 || green_size == 0 || blue_size == 0)
        panic("unsupported Limine framebuffer");
    fb = address;
    width = w;
    height = h;
    pitch = p;
    bpp = bits;
    model = m;
    rs = red_size;
    rshift = red_shift;
    gs = green_size;
    gshift = green_shift;
    bs = blue_size;
    bshift = blue_shift;
    if (!graphics_surface_init(&canvas, backbuffer, (uint32_t)w, (uint32_t)h, (uint32_t)w * 4))
        panic("framebuffer surface initialization failed");
    graphics_dirty_reset((uint32_t)w, (uint32_t)h);
    graphics_surface_clear(&canvas, 0x18243aff);
    graphics_present();
    graphics_dirty_reset((uint32_t)w, (uint32_t)h);
    klogf(LOG_INFO, "Framebuffer %ux%u pitch=%u bpp=%u RGB masks=%u/%u %u/%u %u/%u", (unsigned)w,
          (unsigned)h, (unsigned)p, bits, red_size, red_shift, green_size, green_shift, blue_size,
          blue_shift);
}

void graphics_present(void) {
    if (!fb)
        return;
    graphics_rect_t dirty[256];
    bool full;
    size_t count = graphics_take_dirty(dirty, 256, &full);
    if (full) {
        dirty[0] = (graphics_rect_t){0, 0, (int32_t)width, (int32_t)height};
        count = 1;
    }
    for (size_t i = 0; i < count; i++) {
        graphics_rect_t rect = dirty[i];
        for (int32_t y = rect.y; y < rect.y + rect.height; y++) {
            volatile uint32_t *row = (volatile uint32_t *)(fb + (uint64_t)y * pitch);
            const uint32_t *source = &backbuffer[(uint64_t)y * width + (uint32_t)rect.x];
            for (int32_t x = 0; x < rect.width; x++)
                row[rect.x + x] = pixel_format(source[x]);
        }
    }
}

graphics_surface_t *graphics_framebuffer_surface(void) { return &canvas; }

bool graphics_load_font(const char *path) {
    const vfs_node_t *node = vfs_lookup(path);
    if (!node || node->type != VFS_FILE || node->size < 32)
        return false;
    const uint8_t *font = node->data;
    if (font[0] != 0x72 || font[1] != 0xb5 || font[2] != 0x4a || font[3] != 0x86 ||
        *(const uint32_t *)(font + 8) != 32 || *(const uint32_t *)(font + 12) != 1)
        return false;
    uint32_t glyphs = *(const uint32_t *)(font + 16);
    uint32_t charsize = *(const uint32_t *)(font + 20);
    uint32_t height = *(const uint32_t *)(font + 24);
    uint32_t width = *(const uint32_t *)(font + 28);
    if (!glyphs || !charsize || width != 8 || height != 16 || glyphs > (node->size - 32) / charsize)
        return false;
    runtime_font = font;
    runtime_font_size = (size_t)node->size;
    return true;
}

void graphics_draw_texture(const graphics_texture_t *texture, graphics_rect_t destination) {
    graphics_surface_draw_texture(&canvas, texture, destination, 255);
}

bool graphics_load_texture(const char *path, graphics_texture_t *texture) {
    const vfs_node_t *node = vfs_lookup(path);
    return node && node->type == VFS_FILE &&
           graphics_texture_open(texture, node->data, (size_t)node->size);
}

void graphics_clear(uint32_t color) { graphics_surface_clear(&canvas, rgba_from_rgb(color)); }

void put_pixel(int x, int y, uint32_t color) {
    if (!canvas.pixels || x < 0 || y < 0 || (uint64_t)x >= width || (uint64_t)y >= height)
        return;
    uint32_t r = (color >> 16) & 255, g = (color >> 8) & 255, b = color & 255;
    backbuffer[(uint64_t)y * width + (unsigned)x] = r | (g << 8) | (b << 16) | 0xff000000;
}

void draw_rect(int x, int y, int w, int h, uint32_t color) {
    graphics_surface_fill(&canvas, (graphics_rect_t){x, y, w, h}, rgba_from_rgb(color));
}

void draw_line(int x0, int y0, int x1, int y1, uint32_t color) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1, error = dx + dy;
    int min_x = x0 < x1 ? x0 : x1, max_x = x0 > x1 ? x0 : x1;
    int min_y = y0 < y1 ? y0 : y1, max_y = y0 > y1 ? y0 : y1;
    for (;;) {
        put_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1)
            break;
        int twice = 2 * error;
        if (twice >= dy) {
            error += dy;
            x0 += sx;
        }
        if (twice <= dx) {
            error += dx;
            y0 += sy;
        }
    }
    graphics_invalidate((graphics_rect_t){min_x, min_y, max_x - min_x + 1, max_y - min_y + 1});
}

void draw_circle(int cx, int cy, int radius, uint32_t color) {
    if (radius < 0)
        return;
    int x = radius, y = 0, error = 1 - radius;
    while (x >= y) {
        put_pixel(cx + x, cy + y, color);
        put_pixel(cx + y, cy + x, color);
        put_pixel(cx - y, cy + x, color);
        put_pixel(cx - x, cy + y, color);
        put_pixel(cx - x, cy - y, color);
        put_pixel(cx - y, cy - x, color);
        put_pixel(cx + y, cy - x, color);
        put_pixel(cx + x, cy - y, color);
        y++;
        if (error < 0)
            error += 2 * y + 1;
        else {
            x--;
            error += 2 * (y - x) + 1;
        }
    }
    graphics_invalidate(
        (graphics_rect_t){cx - radius, cy - radius, radius * 2 + 1, radius * 2 + 1});
}

void draw_bitmap(int x, int y, int w, int h, const uint32_t *pixels) {
    if (!pixels || w <= 0 || h <= 0)
        return;
    for (int yy = 0; yy < h; yy++)
        for (int xx = 0; xx < w; xx++)
            put_pixel(x + xx, y + yy, pixels[(uint64_t)yy * (unsigned)w + (unsigned)xx]);
    graphics_invalidate((graphics_rect_t){x, y, w, h});
}

static void draw_char_internal(int x, int y, char character, uint32_t foreground,
                               uint32_t background, bool transparent) {
    const uint8_t *font = runtime_font;
    unsigned glyph = (uint8_t)character >= 0x20 ? (uint8_t)character - 0x20 : 0;
    unsigned rows = 16, row_bytes = 1;
    const uint8_t *bits;
    if (font && runtime_font_size >= 32) {
        uint32_t glyph_count = *(const uint32_t *)(font + 16);
        uint32_t charsize = *(const uint32_t *)(font + 20);
        if (glyph >= glyph_count ||
            (uint64_t)32 + ((uint64_t)glyph + 1) * charsize > runtime_font_size)
            glyph = 0;
        rows = *(const uint32_t *)(font + 24);
        row_bytes = (*(const uint32_t *)(font + 28) + 7) / 8;
        bits = font + 32 + (uint64_t)glyph * charsize;
    } else {
        font = terminus_psf_start;
        if (font[0] != 0x36 || font[1] != 0x04)
            return;
        rows = font[3];
        bits = font + 4 + (uint64_t)(uint8_t)character * rows;
    }
    uint32_t fg = pixel_from_rgb(foreground), bg = pixel_from_rgb(background);
    for (unsigned yy = 0; yy < rows; yy++) {
        int py = y + (int)yy;
        if (py < canvas.clip.y || py >= canvas.clip.y + canvas.clip.height || py < 0 ||
            (uint64_t)py >= height)
            continue;
        uint32_t *row = (uint32_t *)(void *)(canvas.pixels + (size_t)py * canvas.stride);
        for (unsigned xx = 0; xx < 8; xx++) {
            int px = x + (int)xx;
            if (px < canvas.clip.x || px >= canvas.clip.x + canvas.clip.width || px < 0 ||
                (uint64_t)px >= width)
                continue;
            if (bits[yy * row_bytes] & (0x80 >> xx))
                row[px] = fg;
            else if (!transparent)
                row[px] = bg;
        }
    }
    graphics_invalidate((graphics_rect_t){x, y, 8, (int32_t)rows});
}
void draw_char(int x, int y, char character, uint32_t foreground, uint32_t background) {
    draw_char_internal(x, y, character, foreground, background, false);
}

void draw_string(int x, int y, const char *string, uint32_t foreground, uint32_t background) {
    if (!string)
        return;
    for (; *string; string++, x += 8) {
        if (*string == '\n') {
            y += 16;
            x -= 8;
            continue;
        }
        draw_char(x, y, *string, foreground, background);
    }
}

void draw_string_transparent(int x, int y, const char *string, uint32_t foreground) {
    if (!string)
        return;
    for (; *string; string++, x += 8) {
        if (*string == '\n') {
            y += 16;
            x -= 8;
            continue;
        }
        draw_char_internal(x, y, *string, foreground, 0, true);
    }
}

void graphics_emergency_text(const char *string, uint32_t color) {
    if (!fb)
        return;
    int x = 8;
    for (; string && *string; string++, x += 8)
        draw_char(x, 8, *string, color, 0);
    graphics_invalidate((graphics_rect_t){0, 0, (int32_t)width, 32});
    graphics_present();
}
uint64_t graphics_width(void) { return width; }
uint64_t graphics_height(void) { return height; }
