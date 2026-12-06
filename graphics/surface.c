#include <kernel/graphics.h>
#include <kernel/string.h>

#define DIRTY_CAPACITY 256

static graphics_rect_t dirty_rects[DIRTY_CAPACITY];
static size_t dirty_count;
static uint32_t dirty_width, dirty_height;
static bool dirty_full;

static uint32_t read_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t premultiply(uint32_t rgba) {
    uint32_t r = rgba >> 24, g = (rgba >> 16) & 255, b = (rgba >> 8) & 255, a = rgba & 255;
    r = (r * a + 127) / 255;
    g = (g * a + 127) / 255;
    b = (b * a + 127) / 255;
    return r | (g << 8) | (b << 16) | (a << 24);
}

static uint32_t blend(uint32_t dst, uint32_t src) {
    uint32_t alpha = src >> 24;
    uint32_t inverse = 255 - alpha;
    uint32_t r = (src & 255) + (((dst & 255) * inverse + 127) / 255);
    uint32_t g = ((src >> 8) & 255) + ((((dst >> 8) & 255) * inverse + 127) / 255);
    uint32_t b = ((src >> 16) & 255) + ((((dst >> 16) & 255) * inverse + 127) / 255);
    uint32_t a = alpha + ((((dst >> 24) & 255) * inverse + 127) / 255);
    if (r > 255)
        r = 255;
    if (g > 255)
        g = 255;
    if (b > 255)
        b = 255;
    if (a > 255)
        a = 255;
    return r | (g << 8) | (b << 16) | (a << 24);
}

static bool intersect(graphics_rect_t a, graphics_rect_t b, graphics_rect_t *out) {
    int64_t left = a.x > b.x ? a.x : b.x;
    int64_t top = a.y > b.y ? a.y : b.y;
    int64_t right_a = (int64_t)a.x + a.width, right_b = (int64_t)b.x + b.width;
    int64_t bottom_a = (int64_t)a.y + a.height, bottom_b = (int64_t)b.y + b.height;
    int64_t right = right_a < right_b ? right_a : right_b;
    int64_t bottom = bottom_a < bottom_b ? bottom_a : bottom_b;
    if (a.width <= 0 || a.height <= 0 || b.width <= 0 || b.height <= 0 || right <= left ||
        bottom <= top)
        return false;
    *out = (graphics_rect_t){(int32_t)left, (int32_t)top, (int32_t)(right - left),
                             (int32_t)(bottom - top)};
    return true;
}

static uint32_t *pixel_at(graphics_surface_t *surface, uint32_t x, uint32_t y) {
    return (uint32_t *)(void *)(surface->pixels + (size_t)y * surface->stride + (size_t)x * 4);
}

bool graphics_surface_init(graphics_surface_t *surface, void *pixels, uint32_t width,
                           uint32_t height, uint32_t stride) {
    if (!surface || !pixels || !width || !height || width > UINT32_MAX / 4 || stride < width * 4)
        return false;
    surface->pixels = pixels;
    surface->width = width;
    surface->height = height;
    surface->stride = stride;
    surface->clip = (graphics_rect_t){0, 0, (int32_t)width, (int32_t)height};
    return true;
}

bool graphics_texture_open(graphics_texture_t *texture, const void *data, size_t size) {
    if (!texture || !data || size < 16)
        return false;
    const uint8_t *bytes = data;
    uint32_t width = read_le32(bytes + 4), height = read_le32(bytes + 8);
    uint64_t pixels = (uint64_t)width * height;
    if (memcmp(bytes, "AFRG", 4) || !width || !height || width > UINT32_MAX / 4 || bytes[12] != 4 ||
        bytes[13] || bytes[14] || bytes[15] || pixels > (SIZE_MAX - 16) / 4 ||
        size < 16 + (size_t)pixels * 4)
        return false;
    *texture = (graphics_texture_t){bytes + 16, width, height, width * 4};
    return true;
}

void graphics_surface_set_clip(graphics_surface_t *surface, graphics_rect_t clip) {
    if (!surface)
        return;
    graphics_rect_t bounds = {0, 0, (int32_t)surface->width, (int32_t)surface->height};
    if (!intersect(bounds, clip, &surface->clip))
        surface->clip = (graphics_rect_t){0, 0, 0, 0};
}

void graphics_surface_clear(graphics_surface_t *surface, uint32_t rgba) {
    if (!surface)
        return;
    uint32_t color = premultiply(rgba);
    for (uint32_t y = 0; y < surface->height; y++) {
        uint32_t *row = pixel_at(surface, 0, y);
        for (uint32_t x = 0; x < surface->width; x++)
            row[x] = color;
    }
    graphics_invalidate((graphics_rect_t){0, 0, (int32_t)surface->width, (int32_t)surface->height});
}

void graphics_surface_fill(graphics_surface_t *surface, graphics_rect_t rect, uint32_t rgba) {
    graphics_rect_t clipped;
    if (!surface || !intersect(rect, surface->clip, &clipped))
        return;
    uint32_t color = premultiply(rgba);
    if ((color >> 24) == 255) {
        for (int32_t y = clipped.y; y < clipped.y + clipped.height; y++) {
            uint32_t *row = pixel_at(surface, (uint32_t)clipped.x, (uint32_t)y);
            for (int32_t x = 0; x < clipped.width; x++)
                row[x] = color;
        }
        graphics_invalidate(clipped);
        return;
    }
    if (!(color >> 24))
        return;
    for (int32_t y = clipped.y; y < clipped.y + clipped.height; y++) {
        uint32_t *row = pixel_at(surface, (uint32_t)clipped.x, (uint32_t)y);
        for (int32_t x = 0; x < clipped.width; x++)
            row[x] = blend(row[x], color);
    }
    graphics_invalidate(clipped);
}

void graphics_surface_fill_rounded(graphics_surface_t *surface, graphics_rect_t rect,
                                   uint32_t radius, uint32_t rgba) {
    graphics_rect_t clipped;
    if (!surface || !intersect(rect, surface->clip, &clipped))
        return;
    if (radius > (uint32_t)(rect.width < rect.height ? rect.width : rect.height) / 2)
        radius = (uint32_t)(rect.width < rect.height ? rect.width : rect.height) / 2;
    uint32_t color = premultiply(rgba);
    int64_t radius_sq = (int64_t)radius * radius;
    for (int32_t y = clipped.y; y < clipped.y + clipped.height; y++) {
        for (int32_t x = clipped.x; x < clipped.x + clipped.width; x++) {
            int64_t cx = x < rect.x + (int32_t)radius ? rect.x + (int32_t)radius
                         : x >= rect.x + rect.width - (int32_t)radius
                             ? rect.x + rect.width - (int32_t)radius - 1
                             : x;
            int64_t cy = y < rect.y + (int32_t)radius ? rect.y + (int32_t)radius
                         : y >= rect.y + rect.height - (int32_t)radius
                             ? rect.y + rect.height - (int32_t)radius - 1
                             : y;
            int64_t dx = x - cx, dy = y - cy;
            if (!radius || dx * dx + dy * dy <= radius_sq)
                *pixel_at(surface, (uint32_t)x, (uint32_t)y) =
                    blend(*pixel_at(surface, (uint32_t)x, (uint32_t)y), color);
        }
    }
    graphics_invalidate(clipped);
}

void graphics_surface_gradient(graphics_surface_t *surface, graphics_rect_t rect, uint32_t top,
                               uint32_t bottom) {
    graphics_rect_t clipped;
    if (!surface || !intersect(rect, surface->clip, &clipped))
        return;
    uint32_t a = premultiply(top), b = premultiply(bottom);
    uint32_t steps = rect.height > 1 ? (uint32_t)rect.height - 1 : 1;
    for (int32_t y = clipped.y; y < clipped.y + clipped.height; y++) {
        uint32_t pos = (uint32_t)(y - rect.y);
        if (pos > steps)
            pos = steps;
        uint32_t color = 0;
        for (unsigned shift = 0; shift < 32; shift += 8) {
            uint32_t av = (a >> shift) & 255, bv = (b >> shift) & 255;
            uint32_t value = (av * (steps - pos) + bv * pos + steps / 2) / steps;
            color |= value << shift;
        }
        for (int32_t x = clipped.x; x < clipped.x + clipped.width; x++) {
            uint32_t *pixel = pixel_at(surface, (uint32_t)x, (uint32_t)y);
            *pixel = blend(*pixel, color);
        }
    }
    graphics_invalidate(clipped);
}

void graphics_surface_draw_texture(graphics_surface_t *surface, const graphics_texture_t *texture,
                                   graphics_rect_t destination, uint8_t opacity) {
    graphics_rect_t clipped;
    if (!surface || !texture || !texture->pixels || !destination.width || !destination.height ||
        destination.width < 0 || destination.height < 0 ||
        !intersect(destination, surface->clip, &clipped))
        return;
    for (int32_t y = clipped.y; y < clipped.y + clipped.height; y++) {
        uint32_t sy = (uint32_t)(((uint64_t)(y - destination.y) * texture->height) /
                                 (uint32_t)destination.height);
        const uint8_t *source_row = texture->pixels + (size_t)sy * texture->stride;
        for (int32_t x = clipped.x; x < clipped.x + clipped.width; x++) {
            uint32_t sx = (uint32_t)(((uint64_t)(x - destination.x) * texture->width) /
                                     (uint32_t)destination.width);
            const uint8_t *p = source_row + (size_t)sx * 4;
            uint32_t alpha = ((uint32_t)p[3] * opacity + 127) / 255;
            uint32_t color = ((uint32_t)p[0] * alpha / 255) | ((uint32_t)p[1] * alpha / 255 << 8) |
                             ((uint32_t)p[2] * alpha / 255 << 16) | (alpha << 24);
            uint32_t *destination_pixel = pixel_at(surface, (uint32_t)x, (uint32_t)y);
            *destination_pixel = blend(*destination_pixel, color);
        }
    }
    graphics_invalidate(clipped);
}

static uint32_t binomial(unsigned n, unsigned k) {
    uint32_t value = 1;
    for (unsigned i = 1; i <= k; i++)
        value = value * (n - i + 1) / i;
    return value;
}

bool graphics_surface_blur_gaussian(graphics_surface_t *surface, graphics_rect_t rect,
                                    uint32_t radius, uint32_t *scratch, size_t scratch_pixels) {
    if (!surface || !scratch || radius > 8 ||
        (uint64_t)surface->width * surface->height > scratch_pixels)
        return false;
    graphics_rect_t clipped;
    if (!intersect(rect, surface->clip, &clipped) || !radius)
        return true;
    unsigned n = radius * 2;
    uint32_t weights[17], sum = 0;
    for (unsigned i = 0; i <= n; i++) {
        weights[i] = binomial(n, i);
        sum += weights[i];
    }
    unsigned normalization_shift = radius * 2;
    uint32_t rounding = normalization_shift ? (1u << (normalization_shift - 1)) : 0;
    for (int32_t y = clipped.y; y < clipped.y + clipped.height; y++) {
        for (int32_t x = clipped.x; x < clipped.x + clipped.width; x++) {
            uint32_t sums[4] = {0, 0, 0, 0};
            for (int32_t k = -(int32_t)radius; k <= (int32_t)radius; k++) {
                int32_t sx = x + k;
                if (sx < clipped.x)
                    sx = clipped.x;
                if (sx >= clipped.x + clipped.width)
                    sx = clipped.x + clipped.width - 1;
                uint32_t value = *pixel_at(surface, (uint32_t)sx, (uint32_t)y);
                uint32_t weight = weights[k + (int32_t)radius];
                for (unsigned c = 0; c < 4; c++)
                    sums[c] += ((value >> (c * 8)) & 255) * weight;
            }
            uint32_t value = 0;
            for (unsigned c = 0; c < 4; c++)
                value |= ((sums[c] + rounding) >> normalization_shift) << (c * 8);
            scratch[(size_t)y * surface->width + (uint32_t)x] = value;
        }
    }
    for (int32_t y = clipped.y; y < clipped.y + clipped.height; y++) {
        for (int32_t x = clipped.x; x < clipped.x + clipped.width; x++) {
            uint32_t sums[4] = {0, 0, 0, 0};
            for (int32_t k = -(int32_t)radius; k <= (int32_t)radius; k++) {
                int32_t sy = y + k;
                if (sy < clipped.y)
                    sy = clipped.y;
                if (sy >= clipped.y + clipped.height)
                    sy = clipped.y + clipped.height - 1;
                uint32_t value = scratch[(size_t)sy * surface->width + (uint32_t)x];
                uint32_t weight = weights[k + (int32_t)radius];
                for (unsigned c = 0; c < 4; c++)
                    sums[c] += ((value >> (c * 8)) & 255) * weight;
            }
            uint32_t value = 0;
            for (unsigned c = 0; c < 4; c++)
                value |= ((sums[c] + rounding) >> normalization_shift) << (c * 8);
            *pixel_at(surface, (uint32_t)x, (uint32_t)y) = value;
        }
    }
    graphics_invalidate(clipped);
    return true;
}

bool graphics_surface_drop_shadow(graphics_surface_t *surface, graphics_surface_t *scratch,
                                  graphics_rect_t rect, uint32_t radius, uint32_t blur_radius,
                                  uint32_t rgba, uint32_t *workspace, size_t workspace_pixels) {
    if (!surface || !scratch || surface->width != scratch->width ||
        surface->height != scratch->height || blur_radius > 8 || !workspace)
        return false;
    graphics_surface_clear(scratch, 0);
    rect.y += (int32_t)blur_radius;
    graphics_surface_fill_rounded(scratch, rect, radius, rgba);
    graphics_rect_t blur_rect = {rect.x - (int32_t)blur_radius, rect.y - (int32_t)blur_radius,
                                 rect.width + (int32_t)(blur_radius * 2),
                                 rect.height + (int32_t)(blur_radius * 2)};
    if (!graphics_surface_blur_gaussian(scratch, blur_rect, blur_radius, workspace,
                                        workspace_pixels))
        return false;
    graphics_rect_t clipped;
    if (intersect(blur_rect, surface->clip, &clipped))
        for (int32_t y = clipped.y; y < clipped.y + clipped.height; y++)
            for (int32_t x = clipped.x; x < clipped.x + clipped.width; x++) {
                uint32_t *dst = pixel_at(surface, (uint32_t)x, (uint32_t)y);
                *dst = blend(*dst, *pixel_at(scratch, (uint32_t)x, (uint32_t)y));
            }
    graphics_invalidate(blur_rect);
    return true;
}

void graphics_dirty_reset(uint32_t width, uint32_t height) {
    dirty_width = width;
    dirty_height = height;
    dirty_count = 0;
    dirty_full = true;
}

void graphics_invalidate(graphics_rect_t rect) {
    graphics_rect_t clipped;
    graphics_rect_t bounds = {0, 0, (int32_t)dirty_width, (int32_t)dirty_height};
    if (dirty_full || !intersect(rect, bounds, &clipped))
        return;
    for (size_t i = 0; i < dirty_count; i++) {
        graphics_rect_t current = dirty_rects[i];
        int64_t right = (int64_t)current.x + current.width;
        int64_t bottom = (int64_t)current.y + current.height;
        if (clipped.x <= right && clipped.y <= bottom &&
            (int64_t)clipped.x + clipped.width >= current.x &&
            (int64_t)clipped.y + clipped.height >= current.y) {
            int32_t left = clipped.x < current.x ? clipped.x : current.x;
            int32_t top = clipped.y < current.y ? clipped.y : current.y;
            int64_t r1 = (int64_t)clipped.x + clipped.width;
            int64_t r2 = (int64_t)current.x + current.width;
            int64_t b1 = (int64_t)clipped.y + clipped.height;
            int64_t b2 = (int64_t)current.y + current.height;
            int64_t r = r1 > r2 ? r1 : r2, b = b1 > b2 ? b1 : b2;
            dirty_rects[i] = (graphics_rect_t){left, top, (int32_t)(r - left), (int32_t)(b - top)};
            return;
        }
    }
    if (dirty_count == DIRTY_CAPACITY) {
        dirty_count = 0;
        dirty_full = true;
        return;
    }
    dirty_rects[dirty_count++] = clipped;
}

size_t graphics_take_dirty(graphics_rect_t *rects, size_t capacity, bool *full_screen) {
    if (!dirty_full && dirty_count > capacity) {
        dirty_count = 0;
        dirty_full = true;
    }
    if (full_screen)
        *full_screen = dirty_full;
    size_t count = dirty_full ? 0 : dirty_count;
    if (!dirty_full && rects)
        for (size_t i = 0; i < count && i < capacity; i++)
            rects[i] = dirty_rects[i];
    dirty_count = 0;
    dirty_full = false;
    return count;
}
