#ifndef GFX_H
#define GFX_H

#include <stdint.h>
#include "font_data.h"

#define SCREEN_W 800
#define SCREEN_H 480

/* 0x00RRGGBB，与开发板 /dev/fb0 的 32 位像素顺序一致 */
static inline uint32_t rgb(int r, int g, int b)
{
    return ((uint32_t)(r & 0xff) << 16) | ((uint32_t)(g & 0xff) << 8) | (uint32_t)(b & 0xff);
}

int gfx_init(void);
void gfx_deinit(void);
void gfx_present(void);

void gfx_clear(uint32_t color);
void gfx_fill_rect(int x, int y, int w, int h, uint32_t color);
void gfx_fill_round_rect(int x, int y, int w, int h, int r, uint32_t color);
void gfx_fill_circle(int cx, int cy, int r, uint32_t color);

void gfx_icon(int cx, int cy, const Icon *icon, uint32_t color);
void gfx_landscape(int x, int y);

/* size 支持 16 / 22 / 42（数字）；返回文本像素宽度 */
int gfx_text_width(int size, const char *utf8);
int gfx_text(int x, int y, int size, const char *utf8, uint32_t color);

/* 按字形位图上下边界在高度 h 的框内垂直居中，返回 gfx_text 使用的 y */
int gfx_text_vcenter(int box_y, int box_h, int size, const char *utf8);
/* 在矩形内水平与垂直居中绘制单行文本 */
void gfx_text_centered(int x, int y, int w, int h, int size, const char *utf8, uint32_t color);

#endif
