#include "gfx.h"
#include "font_data.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define FB_PATH "/dev/fb0"
#define FB_BYTES (SCREEN_W * SCREEN_H * 4)

static int fb_fd = -1;
static uint32_t *fb_mem = NULL;
static uint32_t canvas[SCREEN_W * SCREEN_H];

int gfx_init(void)
{
    fb_fd = open(FB_PATH, O_RDWR);
    if (fb_fd < 0) {
        perror("open /dev/fb0");
        return -1;
    }
    void *p = mmap(NULL, FB_BYTES, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
    if (p == MAP_FAILED) {
        perror("mmap /dev/fb0");
        close(fb_fd);
        fb_fd = -1;
        return -1;
    }
    fb_mem = (uint32_t *)p;
    memset(canvas, 0, sizeof(canvas));
    return 0;
}

void gfx_deinit(void)
{
    if (fb_mem != NULL) {
        munmap(fb_mem, FB_BYTES);
        fb_mem = NULL;
    }
    if (fb_fd >= 0) {
        close(fb_fd);
        fb_fd = -1;
    }
}

void gfx_present(void)
{
    if (fb_mem != NULL) {
        memcpy(fb_mem, canvas, FB_BYTES);
    }
}

void gfx_clear(uint32_t color)
{
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        canvas[i] = color;
    }
}

static void fill_span(int y, int x0, int x1, uint32_t color)
{
    if (y < 0 || y >= SCREEN_H) {
        return;
    }
    if (x0 < 0) {
        x0 = 0;
    }
    if (x1 > SCREEN_W) {
        x1 = SCREEN_W;
    }
    uint32_t *row = canvas + y * SCREEN_W;
    for (int x = x0; x < x1; x++) {
        row[x] = color;
    }
}

void gfx_fill_rect(int x, int y, int w, int h, uint32_t color)
{
    if (w <= 0 || h <= 0) {
        return;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (y + h > SCREEN_H) {
        h = SCREEN_H - y;
    }
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (x + w > SCREEN_W) {
        w = SCREEN_W - x;
    }
    if (w <= 0 || h <= 0) {
        return;
    }
    for (int row = y; row < y + h; row++) {
        uint32_t *p = canvas + row * SCREEN_W + x;
        for (int col = 0; col < w; col++) {
            p[col] = color;
        }
    }
}

static inline uint32_t blend(uint32_t bg, uint32_t fg, unsigned a)
{
    unsigned inv = 255 - a;
    return rgb(((fg >> 16) * a + (bg >> 16) * inv) / 255,
               (((fg >> 8) & 255) * a + ((bg >> 8) & 255) * inv) / 255,
               ((fg & 255) * a + (bg & 255) * inv) / 255);
}

static void shade_pixel(int x, int y, uint32_t color, unsigned alpha)
{
    if ((unsigned)x >= SCREEN_W || (unsigned)y >= SCREEN_H) return;
    uint32_t *p = &canvas[y * SCREEN_W + x];
    *p = blend(*p, color, alpha);
}

void gfx_fill_round_rect(int x, int y, int w, int h, int r, uint32_t color)
{
    if (w <= 0 || h <= 0) {
        return;
    }
    if (r < 0) {
        r = 0;
    }
    if (2 * r > w) {
        r = w / 2;
    }
    if (2 * r > h) {
        r = h / 2;
    }
    if (r == 0) {
        gfx_fill_rect(x, y, w, h, color);
        return;
    }
    /* 坐标放大两倍，按像素中心到圆弧的距离近似覆盖率。只混合边缘。 */
    int inner = (2*r-1)*(2*r-1), outer = (2*r+1)*(2*r+1);
    for (int dy = 0; dy < r; dy++) {
        int yy = 2*(r-dy)-1, inset = 0;
        for (; inset < r; inset++) {
            int xx = 2*(r-inset)-1;
            int dist = xx*xx + yy*yy;
            if (dist <= inner) break;
            if (dist >= outer) continue;
            unsigned alpha = (outer-dist)*255 / (outer-inner);
            int left = x+inset, right = x+w-1-inset;
            shade_pixel(left, y+dy, color, alpha);
            shade_pixel(right, y+dy, color, alpha);
            shade_pixel(left, y+h-1-dy, color, alpha);
            shade_pixel(right, y+h-1-dy, color, alpha);
        }
        fill_span(y+dy, x+inset, x+w-inset, color);
        fill_span(y+h-1-dy, x+inset, x+w-inset, color);
    }
    gfx_fill_rect(x, y+r, w, h-2*r, color);
}

void gfx_fill_circle(int cx, int cy, int r, uint32_t color)
{
    gfx_fill_round_rect(cx-r, cy-r, 2*r, 2*r, r, color);
}

void gfx_icon(int cx, int cy, const Icon *icon, uint32_t color)
{
    int n = icon->size, x = cx - n/2, y = cy - n/2;
    if (x < 0 || y < 0 || x+n > SCREEN_W || y+n > SCREEN_H) return;
    const unsigned char *mask = icon->mask;
    for (int j = 0; j < n; j++) {
        uint32_t *row = canvas + (y+j)*SCREEN_W + x;
        for (int i = 0; i < n; i++) row[i] = blend(row[i], color, *mask++);
    }
}

void gfx_landscape(int x, int y)
{
    if (x < 0 || y < 0 || x+SCENE_W > SCREEN_W || y+SCENE_H > SCREEN_H) return;
    const unsigned char *p = scene_rgb;
    for (int j = 0; j < SCENE_H; j++) {
        uint32_t *row = canvas + (y+j)*SCREEN_W + x;
        for (int i = 0; i < SCENE_W; i++, p+=3) row[i] = rgb(p[0], p[1], p[2]);
    }
}

/* ---------- 文本 ---------- */

static uint32_t next_codepoint(const char **pp)
{
    const unsigned char *s = (const unsigned char *)(*pp);
    uint32_t cp;
    int len = 1;

    if (s[0] < 0x80) {
        cp = s[0];
    } else if ((s[0] & 0xE0) == 0xC0 && s[1] != 0) {
        cp = ((uint32_t)(s[0] & 0x1F) << 6) | (uint32_t)(s[1] & 0x3F);
        len = 2;
    } else if ((s[0] & 0xF0) == 0xE0 && s[1] != 0 && s[2] != 0) {
        cp = ((uint32_t)(s[0] & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) |
             (uint32_t)(s[2] & 0x3F);
        len = 3;
    } else if ((s[0] & 0xF8) == 0xF0 && s[1] != 0 && s[2] != 0 && s[3] != 0) {
        cp = ((uint32_t)(s[0] & 0x07) << 18) | ((uint32_t)(s[1] & 0x3F) << 12) |
             ((uint32_t)(s[2] & 0x3F) << 6) | (uint32_t)(s[3] & 0x3F);
        len = 4;
    } else {
        cp = '?';
    }
    *pp += len;
    return cp;
}

static const Glyph *find_glyph(uint32_t cp, const Glyph *glyphs, int count)
{
    int lo = 0;
    int hi = count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (glyphs[mid].cp == cp) {
            return &glyphs[mid];
        }
        if (glyphs[mid].cp < cp) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return NULL;
}

static const Glyph *find_glyph_for_size(int size, int *count_out, const unsigned char **data_out)
{
    const Glyph *glyphs = font16_glyphs;
    int count = font16_count;
    const unsigned char *data = font16_data;

    if (size == 22) {
        glyphs = font22_glyphs;
        count = font22_count;
        data = font22_data;
    } else if (size == 42) {
        glyphs = font42_glyphs;
        count = font42_count;
        data = font42_data;
    }
    *count_out = count;
    *data_out = data;
    return glyphs;
}

int gfx_text_width(int size, const char *utf8)
{
    int count = 0;
    const unsigned char *data = NULL;
    const Glyph *glyphs = find_glyph_for_size(size, &count, &data);
    const char *p = utf8;
    int width = 0;

    while (*p) {
        uint32_t cp = next_codepoint(&p);
        const Glyph *g = find_glyph(cp, glyphs, count);
        if (g != NULL) {
            width += g->adv;
        }
    }
    return width;
}

int gfx_text(int x, int y, int size, const char *utf8, uint32_t color)
{
    int count = 0;
    const unsigned char *data = NULL;
    const Glyph *glyphs = find_glyph_for_size(size, &count, &data);
    const char *p = utf8;
    int pen_x = x;

    while (*p) {
        uint32_t cp = next_codepoint(&p);
        const Glyph *g = find_glyph(cp, glyphs, count);
        if (g == NULL) {
            continue;
        }
        if (g->w > 0 && g->h > 0) {
            const unsigned char *src = data + g->offset;
            for (int row = 0; row < g->h; row++) {
                int py = y + g->top + row;
                if (py < 0 || py >= SCREEN_H) {
                    continue;
                }
                const unsigned char *line = src + row * g->w;
                uint32_t *dst = canvas + py * SCREEN_W;
                for (int col = 0; col < g->w; col++) {
                    unsigned a = line[col];
                    if (a == 0) {
                        continue;
                    }
                    int px = pen_x + g->left + col;
                    if (px < 0 || px >= SCREEN_W) {
                        continue;
                    }
                    dst[px] = blend(dst[px], color, a);
                }
            }
        }
        pen_x += g->adv;
    }
    return pen_x - x;
}

static void text_ink_bounds(int size, const char *utf8, int *top, int *bottom)
{
    int count = 0;
    const unsigned char *data = NULL;
    const Glyph *glyphs = find_glyph_for_size(size, &count, &data);
    const char *p = utf8;
    int lo = 0;
    int hi = -1;
    int any = 0;

    while (*p) {
        uint32_t cp = next_codepoint(&p);
        const Glyph *g = find_glyph(cp, glyphs, count);
        if (g == NULL || g->w == 0 || g->h == 0) {
            continue;
        }
        int t = g->top;
        int b = g->top + g->h - 1;
        if (!any) {
            lo = t;
            hi = b;
            any = 1;
        } else {
            if (t < lo) lo = t;
            if (b > hi) hi = b;
        }
    }
    if (!any) {
        lo = 0;
        hi = size - 1;
    }
    *top = lo;
    *bottom = hi;
}

int gfx_text_vcenter(int box_y, int box_h, int size, const char *utf8)
{
    if (box_h <= 0) {
        return box_y;
    }
    int top = 0;
    int bottom = 0;
    text_ink_bounds(size, utf8, &top, &bottom);
    return box_y + (box_h - (bottom - top + 1)) / 2 - top;
}

void gfx_text_centered(int x, int y, int w, int h, int size, const char *utf8, uint32_t color)
{
    int width = gfx_text_width(size, utf8);
    gfx_text(x + (w - width) / 2, gfx_text_vcenter(y, h, size, utf8), size, utf8, color);
}
