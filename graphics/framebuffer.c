#include <kernel/graphics.h>
#include <kernel/log.h>
#include <kernel/string.h>
#define FB_MAX_W 1920
#define FB_MAX_H 1080
static uint32_t backbuffer[FB_MAX_W * FB_MAX_H] ALIGNED(64);
static volatile uint8_t *fb;
static uint64_t width, height, pitch;
static uint16_t bpp;
static uint8_t model, rs, rshift, gs, gshift, bs, bshift;
extern const uint8_t terminus_psf_start[], terminus_psf_end[];
static uint32_t pixel_format(uint32_t c) {
    uint32_t r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
    return ((r >> (8 - rs)) << rshift) | ((g >> (8 - gs)) << gshift) | ((b >> (8 - bs)) << bshift);
}
void graphics_init(void *a, uint64_t w, uint64_t h, uint64_t p, uint16_t bits, uint8_t m, uint8_t r,
                   uint8_t rr, uint8_t g, uint8_t gg, uint8_t bl, uint8_t bb) {
    if (!a || !w || !h || w > FB_MAX_W || h > FB_MAX_H || bits != 32 || m != 1)
        panic("unsupported Limine framebuffer");
    fb = a;
    width = w;
    height = h;
    pitch = p;
    bpp = bits;
    model = m;
    rs = r;
    rshift = rr;
    gs = g;
    gshift = gg;
    bs = bl;
    bshift = bb;
    graphics_clear(0x18243a);
    graphics_present();
    klogf(LOG_INFO, "Framebuffer %ux%u pitch=%u bpp=%u RGB masks=%u/%u %u/%u %u/%u", (unsigned)w,
          (unsigned)h, (unsigned)p, bits, r, rr, g, gg, bl, bb);
}
void graphics_present(void) {
    if (!fb)
        return;
    for (uint64_t y = 0; y < height; y++) {
        volatile uint32_t *row = (volatile uint32_t *)(fb + y * pitch);
        for (uint64_t x = 0; x < width; x++)
            row[x] = pixel_format(backbuffer[y * width + x]);
    }
}
void graphics_clear(uint32_t c) {
    for (uint64_t i = 0; i < width * height; i++)
        backbuffer[i] = c;
}
void put_pixel(int x, int y, uint32_t c) {
    if (x < 0 || y < 0 || (uint64_t)x >= width || (uint64_t)y >= height)
        return;
    backbuffer[(uint64_t)y * width + (unsigned)x] = c;
}
void draw_rect(int x, int y, int w, int h, uint32_t c) {
    if (w <= 0 || h <= 0)
        return;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > (int)width ? (int)width : x + w,
        y1 = y + h > (int)height ? (int)height : y + h;
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++)
            put_pixel(xx, yy, c);
}
void draw_line(int x0, int y0, int x1, int y1, uint32_t c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1,
        dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        put_pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * e;
        if (e2 >= dy) {
            e += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            e += dx;
            y0 += sy;
        }
    }
}
void draw_circle(int cx, int cy, int r, uint32_t c) {
    if (r < 0)
        return;
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        put_pixel(cx + x, cy + y, c);
        put_pixel(cx + y, cy + x, c);
        put_pixel(cx - y, cy + x, c);
        put_pixel(cx - x, cy + y, c);
        put_pixel(cx - x, cy - y, c);
        put_pixel(cx - y, cy - x, c);
        put_pixel(cx + y, cy - x, c);
        put_pixel(cx + x, cy - y, c);
        y++;
        if (err < 0)
            err += 2 * y + 1;
        else {
            x--;
            err += 2 * (y - x) + 1;
        }
    }
}
void draw_bitmap(int x, int y, int w, int h, const uint32_t *p) {
    if (!p || w < 0 || h < 0)
        return;
    for (int yy = 0; yy < h; yy++)
        for (int xx = 0; xx < w; xx++)
            put_pixel(x + xx, y + yy, p[(uint64_t)yy * w + xx]);
}
void draw_char(int x, int y, char ch, uint32_t fg, uint32_t bg) {
    const uint8_t *font = terminus_psf_start;
    unsigned glyph = (uint8_t)ch;
    if (font[0] != 0x36 || font[1] != 0x04)
        return;
    unsigned rows = font[3];
    const uint8_t *g = font + 4 + (uint64_t)glyph * rows;
    for (unsigned yy = 0; yy < rows; yy++) {
        uint8_t bits = g[yy];
        for (unsigned xx = 0; xx < 8; xx++)
            put_pixel(x + xx, y + yy, (bits & (0x80 >> xx)) ? fg : bg);
    }
}
void draw_string(int x, int y, const char *s, uint32_t fg, uint32_t bg) {
    if (!s)
        return;
    for (; *s; s++, x += 8) {
        if (*s == '\n') {
            y += 16;
            x -= 8;
            continue;
        }
        draw_char(x, y, *s, fg, bg);
    }
}
void graphics_emergency_text(const char *s, uint32_t c) {
    if (!fb)
        return;
    int x = 8;
    for (; s && *s; s++, x += 8)
        draw_char(x, 8, *s, c, 0x000000);
    graphics_present();
}
uint64_t graphics_width(void) { return width; }
uint64_t graphics_height(void) { return height; }
