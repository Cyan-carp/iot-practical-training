/* 由 tools/gen_font.py 自动生成，请勿手改。 */
#ifndef FONT_DATA_H
#define FONT_DATA_H

#include <stdint.h>

typedef struct {
    uint32_t cp;
    uint8_t adv;
    uint8_t w;
    uint8_t h;
    int8_t left;
    int8_t top;
    uint32_t offset;
} Glyph;

extern const Glyph font16_glyphs[];
extern const int font16_count;
extern const unsigned char font16_data[];
extern const Glyph font22_glyphs[];
extern const int font22_count;
extern const unsigned char font22_data[];
extern const Glyph font42_glyphs[];
extern const int font42_count;
extern const unsigned char font42_data[];
typedef struct { int size; const unsigned char *mask; } Icon;
extern const Icon icon_sprout;
extern const Icon icon_temp;
extern const Icon icon_drop;
extern const Icon icon_sun;
extern const Icon icon_lamp;
extern const Icon icon_bell;
extern const Icon icon_strip;
extern const Icon icon_fan;
extern const Icon icon_grid;
extern const Icon icon_chart;
extern const Icon icon_user;
extern const Icon icon_lock;
#define SCENE_W 250
#define SCENE_H 108
extern const unsigned char scene_rgb[];

#endif
