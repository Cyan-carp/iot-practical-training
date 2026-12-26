#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "bemfa.h"
#include "gfx.h"
#include "touch.h"

#define PAGE_DEVICE 0
#define PAGE_INFO 1

#define HEADER_H 164
#define NAV_Y 424
#define SENSOR_STALE_SEC 60
#define C_BG 0xedf3f0
#define C_CARD 0xffffff
#define C_TEXT 0x15372f
#define C_MUTED 0x526c64
#define C_PRIMARY 0x007656
#define C_HEADER 0x103f37
#define C_SUB 0xc1dfd3
#define C_AMBER 0x995700
#define C_RED 0xb33230
#define C_BORDER 0xd5e2dc
#define C_TRACK 0xa9bab4

typedef struct { int x, y, w, h; } Rect;
static const Rect cards[DEV_COUNT] = {
    [DEV_LED] = {16,176,378,100}, [DEV_RING] = {406,176,378,100},
    [DEV_RGB] = {16,288,378,124}, [DEV_MOTOR] = {406,288,378,124}
};
/* 色带整行分成八块，手指落在色点之间也不会切换电源。 */
#define COLOR_W 44
#define COLOR_H 48
#define COLOR_COUNT 8
static const char *const DEV_TITLE[] = {"补光灯", "报警蜂鸣器", "彩光灯带", "通风电机"};
static const char *const DEV_ON_TEXT[] = {"已开启", "报警中", "已点亮", "运行中"};
static const Icon *const DEV_ICON[] = {&icon_lamp, &icon_bell, &icon_strip, &icon_fan};
static const uint32_t DEV_COLOR[] = {0xaa6500, 0xcb4a3a, 0x7854b9, 0x137499};
static const uint32_t DEV_TINT[] = {0xfff2d9, 0xffeae5, 0xf2ebff, 0xe1f3fa};
static const uint32_t RGB_PRESET[] = {
    0xff0000, 0xff8800, 0xffff00, 0x00ff00, 0x00ffff, 0x0000ff, 0xff00ff, 0xffffff
};
static const uint32_t SWATCH[] = {
    0xef4343, 0xff8728, 0xffcf27, 0x27ba65, 0x11cbd6, 0x3064ed, 0xd04cde, 0xffffff
};

static const char *const RGB_HEX[8] = {
    "ff0000", "ff8800", "ffff00", "00ff00", "00ffff", "0000ff", "ff00ff", "ffffff"
};

/* 登录页布局：左侧深绿品牌区，右侧白色卡片包含账号、密码、登录按钮与单页软键盘。 */
#define LOGIN_TEXT_MAX 31
#define LOGIN_PANEL_W 280
#define LOGIN_CARD_X 296
#define LOGIN_CARD_Y 8
#define LOGIN_CARD_W 488
#define LOGIN_CARD_H 464
#define LOGIN_FIELD_X 320
#define LOGIN_FIELD_W 440
#define LOGIN_FIELD_H 42
#define LOGIN_USER_Y 78
#define LOGIN_PASS_Y 128
#define LOGIN_BTN_Y 180
#define LOGIN_KB_X 322
#define LOGIN_KB_Y 254
#define LOGIN_KB_W 40
#define LOGIN_KB_H 36
#define LOGIN_KB_GAP 4
#define LOGIN_KB_COLS 10
#define LOGIN_KB_ROWS 5
#define LOGIN_LOGOUT_X 548
#define LOGIN_LOGOUT_Y 13
#define LOGIN_LOGOUT_W 96
#define LOGIN_LOGOUT_H 32

static const char *const KB_KEYS[LOGIN_KB_ROWS][LOGIN_KB_COLS] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
    {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", "退格"},
    {"z", "x", "c", "v", "b", "n", "m", ".", "-", "@"},
    {"_", "!", "#", "$", "%", "&", "*", "(", ")", "清空"}
};

static volatile sig_atomic_t g_run = 1;

static char g_toast[32];
static long long g_toast_until = 0;

static int g_logged_in = 0;
static int g_login_focus = 0;
static char g_login_user[LOGIN_TEXT_MAX + 1];
static char g_login_pass[LOGIN_TEXT_MAX + 1];
static char g_login_msg[32];
static int g_auth_ready = 0;
static char g_auth_user[64];
static char g_auth_hash[65];

static void on_signal(int sig)
{
    (void)sig;
    g_run = 0;
}

static void show_toast(const char *text)
{
    strncpy(g_toast, text, sizeof(g_toast) - 1);
    g_toast[sizeof(g_toast) - 1] = '\0';
    g_toast_until = mono_ms() + 1800;
}

static void trim_line(char *s)
{
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' ||
                       s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    char *p = s;
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (p != s) {
        memmove(s, p, strlen(p) + 1);
    }
}

static int read_value_from_file(const char *path, const char *key, char *out, size_t n)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        return 0;
    }
    char line[256];
    size_t klen = strlen(key);
    int found = 0;
    while (fgets(line, sizeof(line), fp) != NULL) {
        trim_line(line);
        if (strncmp(line, key, klen) == 0 && line[klen] == '=') {
            const char *v = line + klen + 1;
            while (*v == ' ' || *v == '\t') {
                v++;
            }
            strncpy(out, v, n - 1);
            out[n - 1] = '\0';
            trim_line(out);
            if (out[0] != '\0') {
                found = 1;
            }
            break;
        }
    }
    fclose(fp);
    return found;
}

static int load_value(const char *key, char *out, size_t n)
{
    out[0] = '\0';
    const char *env = getenv(key);
    if (env != NULL && env[0] != '\0') {
        strncpy(out, env, n - 1);
        out[n - 1] = '\0';
        trim_line(out);
        return (out[0] != '\0') ? 0 : -1;
    }
    if (read_value_from_file(".env", key, out, n)) {
        return 0;
    }
    if (read_value_from_file("/tmp/.env", key, out, n)) {
        return 0;
    }
    return -1;
}

static int load_uid(char *out, size_t n)
{
    return load_value("BEMFA_UID", out, n);
}

typedef struct {
    uint32_t h[8];
    uint64_t bits;
    unsigned char buf[64];
    size_t used;
} Sha256;

static uint32_t sha_rotr(uint32_t x, int n)
{
    return (x >> n) | (x << (32 - n));
}

static void sha256_block(Sha256 *c, const unsigned char *p)
{
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    };
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) |
               ((uint32_t)p[i * 4 + 2] << 8) | (uint32_t)p[i * 4 + 3];
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = sha_rotr(w[i - 15], 7) ^ sha_rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = sha_rotr(w[i - 2], 17) ^ sha_rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = c->h[0], b = c->h[1], cc = c->h[2], d = c->h[3];
    uint32_t e = c->h[4], f = c->h[5], g = c->h[6], h = c->h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t s1 = sha_rotr(e, 6) ^ sha_rotr(e, 11) ^ sha_rotr(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + s1 + ch + k[i] + w[i];
        uint32_t s0 = sha_rotr(a, 2) ^ sha_rotr(a, 13) ^ sha_rotr(a, 22);
        uint32_t maj = (a & b) ^ (a & cc) ^ (b & cc);
        uint32_t t2 = s0 + maj;
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = cc;
        cc = b;
        b = a;
        a = t1 + t2;
    }
    c->h[0] += a;
    c->h[1] += b;
    c->h[2] += cc;
    c->h[3] += d;
    c->h[4] += e;
    c->h[5] += f;
    c->h[6] += g;
    c->h[7] += h;
}

static void sha256_update(Sha256 *c, const unsigned char *data, size_t len)
{
    c->bits += (uint64_t)len * 8;
    while (len > 0) {
        size_t take = sizeof(c->buf) - c->used;
        if (take > len) {
            take = len;
        }
        memcpy(c->buf + c->used, data, take);
        c->used += take;
        data += take;
        len -= take;
        if (c->used == sizeof(c->buf)) {
            sha256_block(c, c->buf);
            c->used = 0;
        }
    }
}

static void sha256_hex(const char *text, char out[65])
{
    Sha256 c;
    c.h[0] = 0x6a09e667;
    c.h[1] = 0xbb67ae85;
    c.h[2] = 0x3c6ef372;
    c.h[3] = 0xa54ff53a;
    c.h[4] = 0x510e527f;
    c.h[5] = 0x9b05688c;
    c.h[6] = 0x1f83d9ab;
    c.h[7] = 0x5be0cd19;
    c.bits = 0;
    c.used = 0;
    sha256_update(&c, (const unsigned char *)text, strlen(text));
    uint64_t bits = c.bits;
    unsigned char pad[128];
    memset(pad, 0, sizeof(pad));
    pad[0] = 0x80;
    size_t padlen = (c.used < 56) ? (56 - c.used) : (120 - c.used);
    sha256_update(&c, pad, padlen);
    unsigned char lenb[8];
    for (int i = 0; i < 8; i++) {
        lenb[i] = (unsigned char)(bits >> (56 - 8 * i));
    }
    sha256_update(&c, lenb, 8);
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            out[i * 8 + j] = hex[(c.h[i] >> (28 - j * 4)) & 0xf];
        }
    }
    out[64] = '\0';
}

static int valid_sha256_hex(const char *s)
{
    if (strlen(s) != 64) {
        return 0;
    }
    for (int i = 0; i < 64; i++) {
        char c = s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            return 0;
        }
    }
    return 1;
}

static void load_login_config(void)
{
    g_auth_ready = 0;
    if (load_value("TERMINAL_USER", g_auth_user, sizeof(g_auth_user)) == 0 &&
        load_value("TERMINAL_PASS_HASH", g_auth_hash, sizeof(g_auth_hash)) == 0 &&
        valid_sha256_hex(g_auth_hash)) {
        g_auth_ready = 1;
    } else {
        printf("[login] 未配置 TERMINAL_USER / TERMINAL_PASS_HASH，登录功能不可用\n");
        fflush(stdout);
    }
}

static int is_pending(const DevCtrl *d)
{
    return d->pending[0] != '\0';
}

static void format_age(char *buf, size_t n, long long t)
{
    if (t <= 0) {
        snprintf(buf, n, "--");
        return;
    }
    long long age = mono_sec() - t;
    if (age < 0) {
        age = 0;
    }
    if (age < 5) {
        snprintf(buf, n, "刚刚");
    } else if (age < 60) {
        snprintf(buf, n, "%lld 秒前", age);
    } else if (age < 3600) {
        snprintf(buf, n, "%lld 分钟前", age / 60);
    } else {
        snprintf(buf, n, "%lld 小时前", age / 3600);
    }
}

static void format_duration(char *buf, size_t n, long long since)
{
    if (since <= 0) {
        snprintf(buf, n, "--");
        return;
    }
    long long d = mono_sec() - since;
    if (d < 0) {
        d = 0;
    }
    snprintf(buf, n, "%02lld:%02lld:%02lld", d / 3600, (d % 3600) / 60, d % 60);
}

static void dev_state_text(int dev, const DevCtrl *d, const char **txt, uint32_t *col)
{
    if (is_pending(d)) {
        *txt = "指令已发送";
        *col = C_AMBER;
    } else if (d->state == DEV_ON) {
        *txt = DEV_ON_TEXT[dev];
        *col = dev == DEV_RING ? C_RED : C_PRIMARY;
    } else if (d->state == DEV_OFF) {
        *txt = "已关闭";
        *col = C_MUTED;
    } else if (d->state == DEV_TIMEOUT) {
        *txt = "未响应";
        *col = C_RED;
    } else {
        *txt = "待机";
        *col = C_MUTED;
    }
}

static void right_text(int right, int y, int size, const char *text, uint32_t color)
{
    gfx_text(right - gfx_text_width(size, text), y, size, text, color);
}

static Rect logout_rect(void)
{
    return (Rect){LOGIN_LOGOUT_X, LOGIN_LOGOUT_Y, LOGIN_LOGOUT_W, LOGIN_LOGOUT_H};
}

static void draw_logout_button(void)
{
    Rect r = logout_rect();
    gfx_fill_round_rect(r.x, r.y, r.w, r.h, 16, 0x2f6a5c);
    gfx_fill_round_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 15, 0x1d564a);
    gfx_text_centered(r.x, r.y, r.w, r.h, 16, "退出登录", C_CARD);
}

static void draw_header(const AppState *s)
{
    gfx_fill_rect(0, 0, SCREEN_W, HEADER_H, C_HEADER);
    gfx_icon(37, 29, &icon_sprout, 0xc2ef81);
    gfx_text(64, 14, 22, "智慧农业大棚", C_CARD);
    const char *label = "云平台离线";
    uint32_t dot = 0xff9989;
    if (s->link == LINK_CONNECTED) {
        label = "云平台在线";
        dot = 0xa7f490;
    } else if (s->link == LINK_CONNECTING) {
        label = "云平台连接中";
        dot = 0xffcf77;
    }
    gfx_fill_circle(762 - gfx_text_width(16, label), 29, 5, dot);
    right_text(778, 18, 16, label, C_CARD);
    if (g_logged_in) {
        draw_logout_button();
    }
    gfx_fill_rect(24, 56, 752, 1, 0x356056);
}

static void draw_summary(const AppState *s, int fresh_dht, int fresh_lux)
{
    static const char *const labels[] = {"空气温度", "空气湿度", "光照强度"};
    static const char *const units[] = {"℃", "%", "lux"};
    static const Icon *const icons[] = {&icon_temp, &icon_drop, &icon_sun};
    static const uint32_t colors[] = {0xffb98b, 0x87dafc, 0xffda77};
    char value[3][24] = {"--", "--", "--"};
    if (fresh_dht) {
        snprintf(value[0], sizeof(value[0]), "%.1f", s->temp);
        snprintf(value[1], sizeof(value[1]), "%.0f", s->humi);
    }
    if (fresh_lux) snprintf(value[2], sizeof(value[2]), "%d", s->lux);
    gfx_landscape(SCREEN_W-SCENE_W, HEADER_H-SCENE_H);
    for (int i = 0; i < 3; i++) {
        int x = 26 + 184*i;
        if (i) gfx_fill_rect(x-24, 76, 1, 66, 0x41675e);
        gfx_icon(x+10, 84, icons[i], colors[i]);
        gfx_text(x+28, 73, 16, labels[i], C_SUB);
        int limit = 145 - gfx_text_width(22, units[i]);
        int size = gfx_text_width(42, value[i]) <= limit ? 42 : 22;
        if (gfx_text_width(size, value[i]) > limit) strcpy(value[i], "--");
        int w = gfx_text(x, size == 42 ? 94 : 116, size, value[i], C_CARD);
        gfx_text(x+w+6, 116, 22, units[i], C_SUB);
    }
}

static Rect color_row(void)
{
    Rect r = cards[DEV_RGB];
    int w = COLOR_W * COLOR_COUNT;
    return (Rect){r.x+(r.w-w)/2, r.y+r.h-COLOR_H-4, w, COLOR_H};
}

static void draw_colors(const AppState *s)
{
    Rect row = color_row();
    int cy = row.y + row.h/2;
    for (int j = 0; j < COLOR_COUNT; j++) {
        int cx = row.x + j*COLOR_W + COLOR_W/2;
        if (s->rgb_has_color && s->rgb_color == RGB_PRESET[j]) {
            gfx_fill_circle(cx, cy, 18, C_TEXT);
            gfx_fill_circle(cx, cy, 15, C_CARD);
        }
        if (SWATCH[j] == C_CARD) gfx_fill_circle(cx, cy, 14, 0x9aafa6);
        gfx_fill_circle(cx, cy, 13, SWATCH[j]);
    }
}

static void draw_device_cards(const AppState *s)
{
    for (int i = 0; i < DEV_COUNT; i++) {
        Rect r = cards[i];
        const DevCtrl *d = &s->dev[i];
        const char *state;
        uint32_t color;
        dev_state_text(i, d, &state, &color);
        int pending = is_pending(d);
        int on = pending ? strcmp(d->pending, "off") != 0 : d->state == DEV_ON;
        int cy = i == DEV_RGB ? r.y+38 : r.y+r.h/2;
        uint32_t edge = pending ? 0xe7a339 : d->state == DEV_TIMEOUT ? 0xe88c7b :
                        on ? 0x69b79a : C_BORDER;
        gfx_fill_round_rect(r.x, r.y+2, r.w, r.h, 16, 0xdfe9e4);
        gfx_fill_round_rect(r.x, r.y, r.w, r.h, 16, edge);
        gfx_fill_round_rect(r.x+1, r.y+1, r.w-2, r.h-2, 15, C_CARD);
        gfx_fill_round_rect(r.x+18, cy-27, 54, 54, 16, DEV_TINT[i]);
        gfx_icon(r.x+45, cy, DEV_ICON[i], DEV_COLOR[i]);
        gfx_text(r.x+88, cy-30, 22, DEV_TITLE[i], C_TEXT);
        gfx_text(r.x+88, cy+4, 16, state, color);
        int tx = r.x+r.w-92;
        uint32_t track = pending ? 0xe4971b : on ? C_PRIMARY : C_TRACK;
        gfx_fill_round_rect(tx, cy-19, 70, 38, 19, track);
        gfx_fill_circle(tx+(on ? 51 : 19), cy, 15, C_CARD);
        if (i == DEV_RGB) draw_colors(s);
    }
}

static void draw_status_page(const AppState *s, int fresh_dht, int fresh_lux)
{
    char buf[64], age[40];
    gfx_text(26, 74, 16, "本次在线时长", C_SUB);
    format_duration(buf, sizeof(buf), s->link == LINK_CONNECTED ? s->link_since : 0);
    int size = gfx_text_width(42, buf) <= 285 ? 42 : 22;
    gfx_text(24, size == 42 ? 94 : 113, size, buf, C_CARD);
    gfx_fill_rect(324, 76, 1, 66, 0x41675e);
    gfx_text(354, 74, 16, "服务地址", C_SUB);
    snprintf(buf, sizeof(buf), "%s", s->server);
    if (gfx_text_width(22, buf) > 415) {
        int n = (int)strlen(buf) - 3;
        while (n > 0 && gfx_text_width(22, buf) > 415) strcpy(buf + --n, "...");
    }
    gfx_text(354, 111, 22, buf, C_CARD);

    gfx_fill_round_rect(16, 176, 768, 236, 16, C_CARD);
    gfx_text(38, 184, 16, "设备与数据", C_MUTED);
    gfx_text(296, 184, 16, "状态 / 读数", C_MUTED);
    right_text(760, 184, 16, "上次更新", C_MUTED);
    for (int i = 0; i < DEV_COUNT+2; i++) {
        int y = 212 + i*32;
        const char *name, *value = "--";
        uint32_t color = C_MUTED;
        long long t;
        if (i < 2) {
            name = i == 0 ? "空气温湿度" : "光照强度";
            t = i == 0 ? s->dht_time : s->lux_time;
            if (i == 0 ? fresh_dht : fresh_lux) {
                if (i == 0) snprintf(buf, sizeof(buf), "%.1f ℃  /  %.0f %%", s->temp, s->humi);
                else snprintf(buf, sizeof(buf), "%d lux", s->lux);
                if (gfx_text_width(16, buf) < 260) value = buf;
                color = C_TEXT;
            } else if (t > 0) {
                value = "数据已过期";
                color = C_AMBER;
            }
        } else {
            const DevCtrl *d = &s->dev[i-2];
            name = DEV_TITLE[i-2];
            dev_state_text(i-2, d, &value, &color);
            t = is_pending(d) ? d->pending_deadline/1000 - 12 : d->state_time;
        }
        gfx_fill_rect(38, y, 722, 1, 0xe4ece8);
        gfx_text(38, y+5, 16, name, C_TEXT);
        gfx_text(296, y+5, 16, value, color);
        format_age(age, sizeof(age), t);
        right_text(760, y+5, 16, age, C_MUTED);
    }
}

static void draw_nav(int page)
{
    gfx_fill_rect(0, NAV_Y, SCREEN_W, SCREEN_H-NAV_Y, C_CARD);
    gfx_fill_rect(0, NAV_Y, SCREEN_W, 1, C_BORDER);
    gfx_fill_rect(SCREEN_W/2, NAV_Y+14, 1, 28, C_BORDER);
    for (int i = 0; i < 2; i++) {
        int cx = (2*i+1)*SCREEN_W/4;
        uint32_t color = page == i ? C_PRIMARY : C_MUTED;
        if (page == i) gfx_fill_rect(cx-64, NAV_Y, 128, 4, color);
        gfx_icon(cx-51, NAV_Y+29, i ? &icon_chart : &icon_grid, color);
        gfx_text(cx-26, NAV_Y+14, 22, i ? "运行状态" : "大棚设备", color);
    }
}

static Rect login_user_rect(void)
{
    return (Rect){LOGIN_FIELD_X, LOGIN_USER_Y, LOGIN_FIELD_W, LOGIN_FIELD_H};
}

static Rect login_pass_rect(void)
{
    return (Rect){LOGIN_FIELD_X, LOGIN_PASS_Y, LOGIN_FIELD_W, LOGIN_FIELD_H};
}

static Rect login_button_rect(void)
{
    return (Rect){LOGIN_FIELD_X, LOGIN_BTN_Y, LOGIN_FIELD_W, LOGIN_FIELD_H};
}

static Rect key_rect(int row, int col)
{
    return (Rect){
        LOGIN_KB_X + col * (LOGIN_KB_W + LOGIN_KB_GAP),
        LOGIN_KB_Y + row * (LOGIN_KB_H + LOGIN_KB_GAP),
        LOGIN_KB_W,
        LOGIN_KB_H
    };
}

static int in_rect(Rect r, int x, int y)
{
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

static int key_is_special(int row, int col)
{
    return (row == 2 && col == 9) || (row == 4 && col == 9);
}

static void draw_login_field(const Rect *r, int focused, const char *value,
                             const char *placeholder, const Icon *icon, int masked)
{
    gfx_fill_round_rect(r->x, r->y + 2, r->w, r->h, 12, 0xe3ece7);
    gfx_fill_round_rect(r->x, r->y, r->w, r->h, 12, focused ? C_PRIMARY : C_BORDER);
    gfx_fill_round_rect(r->x + 1, r->y + 1, r->w - 2, r->h - 2, 11, 0xfbfdfc);
    gfx_icon(r->x + 24, r->y + r->h / 2, icon, focused ? C_PRIMARY : C_MUTED);

    char hidden[LOGIN_TEXT_MAX + 1];
    const char *shown = value;
    if (masked) {
        size_t n = strlen(value);
        for (size_t i = 0; i < n; i++) {
            hidden[i] = '*';
        }
        hidden[n] = '\0';
        shown = hidden;
    }
    int tx = r->x + 48;
    const char *text = value[0] == '\0' ? placeholder : shown;
    int ty = gfx_text_vcenter(r->y, r->h, 22, text);
    gfx_text(tx, ty, 22, text, value[0] == '\0' ? 0x90a69e : C_TEXT);
    if (focused && ((mono_ms() / 500) & 1) == 0) {
        int w = value[0] == '\0' ? 0 : gfx_text_width(22, shown);
        gfx_fill_rect(tx + w + 2, r->y + 11, 2, 20, C_PRIMARY);
    }
}

static void draw_login(void)
{
    gfx_clear(C_BG);
    gfx_fill_rect(0, 0, LOGIN_PANEL_W, SCREEN_H, C_HEADER);
    gfx_icon(40, 44, &icon_sprout, 0xc2ef81);
    gfx_text(68, 28, 22, "智慧农业大棚", C_CARD);
    gfx_text(68, 58, 16, "环境监控与设备管理", C_SUB);
    gfx_fill_rect(24, 96, 232, 1, 0x356056);
    gfx_text(28, 120, 22, "欢迎使用", C_CARD);
    gfx_text(28, 158, 16, "登录后查看棚内环境", C_SUB);
    gfx_text(28, 184, 16, "并控制大棚设备", C_SUB);
    gfx_landscape(22, 360);

    gfx_fill_round_rect(LOGIN_CARD_X, LOGIN_CARD_Y + 3, LOGIN_CARD_W, LOGIN_CARD_H, 20, 0xdde8e2);
    gfx_fill_round_rect(LOGIN_CARD_X, LOGIN_CARD_Y, LOGIN_CARD_W, LOGIN_CARD_H, 20, C_CARD);
    gfx_text(LOGIN_FIELD_X, 24, 22, "欢迎登录", C_TEXT);
    gfx_text(LOGIN_FIELD_X, 52, 16, "请输入账号和密码", C_MUTED);

    Rect ur = login_user_rect();
    Rect pr = login_pass_rect();
    draw_login_field(&ur, g_login_focus == 0, g_login_user, "请输入账号", &icon_user, 0);
    draw_login_field(&pr, g_login_focus == 1, g_login_pass, "请输入密码", &icon_lock, 1);

    Rect br = login_button_rect();
    gfx_fill_round_rect(br.x, br.y + 2, br.w, br.h, 12, 0x064e40);
    gfx_fill_round_rect(br.x, br.y, br.w, br.h, 12, C_PRIMARY);
    gfx_text_centered(br.x, br.y, br.w, br.h, 22, "登录", C_CARD);

    if (g_login_msg[0] != '\0') {
        gfx_text(LOGIN_FIELD_X, 228, 16, g_login_msg, C_RED);
    }

    for (int row = 0; row < LOGIN_KB_ROWS; row++) {
        for (int col = 0; col < LOGIN_KB_COLS; col++) {
            Rect k = key_rect(row, col);
            int special = key_is_special(row, col);
            gfx_fill_round_rect(k.x, k.y + 1, k.w, k.h, 8, 0xd7e3dd);
            gfx_fill_round_rect(k.x, k.y, k.w, k.h, 8, special ? 0x9ec6b3 : C_BORDER);
            gfx_fill_round_rect(k.x + 1, k.y + 1, k.w - 2, k.h - 2, 7,
                                special ? 0xdaeee4 : 0xf5f9f7);
            const char *label = KB_KEYS[row][col];
            int size = (unsigned char)label[0] < 0x80 ? 22 : 16;
            int tw = gfx_text_width(size, label);
            int ty = gfx_text_vcenter(k.y, k.h, size, size == 22 ? "1" : label);
            gfx_text(k.x + (k.w - tw) / 2, ty, size, label, special ? C_PRIMARY : C_TEXT);
        }
    }
}

static char *login_active_buf(void)
{
    return g_login_focus == 0 ? g_login_user : g_login_pass;
}

static void login_append(char c)
{
    char *buf = login_active_buf();
    size_t n = strlen(buf);
    if (n < LOGIN_TEXT_MAX) {
        buf[n] = c;
        buf[n + 1] = '\0';
        g_login_msg[0] = '\0';
    }
}

static void login_backspace(void)
{
    char *buf = login_active_buf();
    size_t n = strlen(buf);
    if (n > 0) {
        buf[n - 1] = '\0';
        g_login_msg[0] = '\0';
    }
}

static void login_clear_active(void)
{
    login_active_buf()[0] = '\0';
    g_login_msg[0] = '\0';
}

static int hex_ieq(const char *a, const char *b)
{
    for (int i = 0; i < 64; i++) {
        char x = a[i];
        char y = b[i];
        if (x >= 'A' && x <= 'F') {
            x = (char)(x - 'A' + 'a');
        }
        if (y >= 'A' && y <= 'F') {
            y = (char)(y - 'A' + 'a');
        }
        if (x != y) {
            return 0;
        }
    }
    return a[64] == '\0';
}

static void login_submit(void)
{
    g_login_msg[0] = '\0';
    if (!g_auth_ready) {
        strcpy(g_login_msg, "未配置登录账号");
        printf("[login] 登录失败：未配置账号\n");
        fflush(stdout);
        return;
    }
    if (g_login_user[0] == '\0' || g_login_pass[0] == '\0') {
        strcpy(g_login_msg, "请输入账号和密码");
        return;
    }
    char hash[65];
    sha256_hex(g_login_pass, hash);
    if (strcmp(g_login_user, g_auth_user) == 0 && hex_ieq(hash, g_auth_hash)) {
        g_logged_in = 1;
        g_login_user[0] = '\0';
        g_login_pass[0] = '\0';
        g_login_msg[0] = '\0';
        printf("[login] 登录成功\n");
        fflush(stdout);
        show_toast("登录成功");
    } else {
        strcpy(g_login_msg, "账号或密码错误");
        printf("[login] 登录失败\n");
        fflush(stdout);
    }
}

static void handle_login_click(int px, int py)
{
    if (in_rect(login_user_rect(), px, py)) {
        g_login_focus = 0;
        g_login_msg[0] = '\0';
        return;
    }
    if (in_rect(login_pass_rect(), px, py)) {
        g_login_focus = 1;
        g_login_msg[0] = '\0';
        return;
    }
    if (in_rect(login_button_rect(), px, py)) {
        login_submit();
        return;
    }
    for (int row = 0; row < LOGIN_KB_ROWS; row++) {
        for (int col = 0; col < LOGIN_KB_COLS; col++) {
            if (!in_rect(key_rect(row, col), px, py)) {
                continue;
            }
            if (row == 2 && col == 9) {
                login_backspace();
            } else if (row == 4 && col == 9) {
                login_clear_active();
            } else {
                login_append(KB_KEYS[row][col][0]);
            }
            return;
        }
    }
}

static void draw_page(const AppState *s, int page)
{
    long long now = mono_sec();
    int dht = s->has_dht && now-s->dht_time <= SENSOR_STALE_SEC;
    int lux = s->has_lux && now-s->lux_time <= SENSOR_STALE_SEC;
    gfx_clear(C_BG);
    draw_header(s);
    if (page == PAGE_DEVICE) {
        draw_summary(s, dht, lux);
        draw_device_cards(s);
    } else {
        draw_status_page(s, dht, lux);
    }
    draw_nav(page);
    if (g_toast[0] && mono_ms() < g_toast_until) {
        int w = gfx_text_width(16, g_toast), x = (SCREEN_W-w)/2;
        gfx_fill_round_rect(x-18, NAV_Y+8, w+36, 40, 12, C_HEADER);
        gfx_text(x, NAV_Y+17, 16, g_toast, C_CARD);
    }
}

static void on_toggle(int dev)
{
    AppState s;
    bemfa_snapshot(&s);
    const DevCtrl *d = &s.dev[dev];
    if (is_pending(d)) {
        return;
    }
    const char *msg = (d->state == DEV_ON) ? "off" : "on";
    if (bemfa_command(dev, msg) != 0) {
        show_toast("未连接，无法控制");
    }
}

static void on_rgb_color(int idx)
{
    AppState s;
    bemfa_snapshot(&s);
    if (is_pending(&s.dev[DEV_RGB])) {
        return;
    }
    if (bemfa_command(DEV_RGB, RGB_HEX[idx]) != 0) {
        show_toast("未连接，无法控制");
    }
}

static void handle_click(int px, int py, int *page)
{
    if (py >= NAV_Y) {
        *page = (px < SCREEN_W / 2) ? PAGE_DEVICE : PAGE_INFO;
        return;
    }
    if (*page != PAGE_DEVICE) {
        return;
    }
    for (int i = 0; i < DEV_COUNT; i++) {
        Rect r = cards[i];
        if (px < r.x || px >= r.x+r.w || py < r.y || py >= r.y+r.h) continue;
        if (i == DEV_RGB) {
            Rect row = color_row();
            if (py >= row.y) {
                int idx = px < row.x ? 0 : (px-row.x)/COLOR_W;
                on_rgb_color(idx < COLOR_COUNT ? idx : COLOR_COUNT-1);
                return;
            }
        }
        on_toggle(i);
        return;
    }
}

static void logout_action(int *page)
{
    g_logged_in = 0;
    g_login_focus = 0;
    g_login_user[0] = '\0';
    g_login_pass[0] = '\0';
    g_login_msg[0] = '\0';
    *page = PAGE_DEVICE;
    printf("[ui] 已退出登录\n");
    fflush(stdout);
}

int main(void)
{
    char uid[128];
    if (load_uid(uid, sizeof(uid)) != 0) {
        fprintf(stderr, "错误：未找到 BEMFA_UID，请在 /tmp/.env 或当前目录 .env 写入 BEMFA_UID=你的私钥，或设置环境变量 BEMFA_UID\n");
        return 1;
    }
    load_login_config();

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    if (gfx_init() != 0) {
        return 1;
    }
    const char *touch_path = getenv("TERMINAL_TOUCH"); /* 调试：TERMINAL_TOUCH 覆盖触摸设备路径 */
    if (touch_path == NULL || touch_path[0] == '\0') {
        touch_path = TOUCH_PATH;
    }
    if (touch_open(touch_path) != 0) {
        gfx_deinit();
        return 1;
    }
    if (bemfa_start(uid) != 0) {
        touch_close();
        gfx_deinit();
        return 1;
    }

    int page = PAGE_DEVICE;
    const char *start_page = getenv("TERMINAL_PAGE"); /* 调试：TERMINAL_PAGE=info 直接进入运行状态页 */
    if (start_page != NULL && strcmp(start_page, "info") == 0) {
        page = PAGE_INFO;
    }
    int dirty = 1;
    int last_sec = -1;
    int last_blink = -1;
    AppState snap;
    AppState prev;
    memset(&prev, 0, sizeof(prev));
    bemfa_snapshot(&snap);

    while (g_run) {
        int cx = 0;
        int cy = 0;
        if (touch_wait_click(100, &cx, &cy)) {
            printf("[ui] 点击 x=%d y=%d\n", cx, cy);
            fflush(stdout);
            if (!g_logged_in) {
                handle_login_click(cx, cy);
            } else if (in_rect(logout_rect(), cx, cy)) {
                logout_action(&page);
            } else {
                handle_click(cx, cy, &page);
            }
            dirty = 1;
        }
        bemfa_snapshot(&snap);
        if (memcmp(&snap, &prev, sizeof(snap)) != 0) {
            prev = snap;
            dirty = 1;
        }
        int now_sec = (int)mono_sec();
        if (now_sec != last_sec) {
            last_sec = now_sec;
            dirty = 1;
        }
        int blink = (int)((mono_ms() / 500) & 1);
        if (blink != last_blink) {
            last_blink = blink;
            if (!g_logged_in) {
                dirty = 1;
            }
        }
        if (g_toast_until && mono_ms() >= g_toast_until) {
            g_toast_until = 0;
            dirty = 1;
        }
        if (dirty) {
            if (g_logged_in) {
                draw_page(&snap, page);
            } else {
                draw_login();
            }
            gfx_present();
            dirty = 0;
        }
    }

    touch_close();
    gfx_deinit();
    printf("程序退出\n");
    return 0;
}
