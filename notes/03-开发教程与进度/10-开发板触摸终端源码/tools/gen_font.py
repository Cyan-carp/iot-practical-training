#!/usr/bin/env python3
"""从本机中文字体生成嵌入式点阵字库 C 源码 (src/font_data.c / font_data.h)。

扫描 src/ 下非生成源码中出现的所有非 ASCII 字符，以及 ASCII 32..126，
按 16px / 22px（全字符）与 42px（数字）生成字库，并绘制图标与温室插画。

用法:
    python tools/gen_font.py [字体文件路径]

默认字体: C:/Windows/Fonts/msyh.ttc（微软雅黑），找不到时回退 simhei.ttf。
生成后重新编译程序即可；后续改动界面文案时重跑本脚本。
"""

import glob
import os
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC_DIR = os.path.join(ROOT, "src")

FONT_CANDIDATES = [
    r"C:\Windows\Fonts\msyh.ttc",
    r"C:\Windows\Fonts\simhei.ttf",
    r"C:\Windows\Fonts\simsun.ttc",
]

SIZES = [
    (16, "font16", True),   # (字号, 表名, 是否包含非 ASCII 字符)
    (22, "font22", True),
    (42, "font42", False),
]


def collect_chars():
    chars = set(chr(c) for c in range(32, 127))
    for path in sorted(glob.glob(os.path.join(SRC_DIR, "*.c")) + glob.glob(os.path.join(SRC_DIR, "*.h"))):
        name = os.path.basename(path)
        if name.startswith("font_data"):
            continue
        with open(path, encoding="utf-8") as f:
            for ch in f.read():
                if ord(ch) > 127 and ch != "\ufeff":
                    chars.add(ch)
    return chars


def render_glyph(font, ch):
    adv = int(round(font.getlength(ch)))
    if adv <= 0:
        adv = 1
    bbox = font.getbbox(ch)
    if bbox is None:
        return adv, 0, 0, 0, 0, b""
    left, top, right, bottom = bbox
    w, h = right - left, bottom - top
    if w <= 0 or h <= 0:
        return adv, 0, 0, left, top, b""
    img = Image.new("L", (w, h), 0)
    draw = ImageDraw.Draw(img)
    draw.text((-left, -top), ch, font=font, fill=255)
    return adv, w, h, left, top, img.tobytes()


def build_table(font_path, size, chars):
    font = ImageFont.truetype(font_path, size)
    glyphs = []
    blob = bytearray()
    for ch in sorted(chars, key=ord):
        adv, w, h, left, top, data = render_glyph(font, ch)
        if w > 255 or h > 255 or adv > 255 or not (-128 <= left <= 127) or not (-128 <= top <= 127):
            raise ValueError("glyph metrics overflow: %r size=%d" % (ch, size))
        glyphs.append((ord(ch), adv, w, h, left, top, len(blob)))
        blob.extend(data)
    return glyphs, blob


def write_c_array(out, ctype, name, values, per_line):
    out.write("const %s %s[] = {\n" % (ctype, name))
    for i in range(0, len(values), per_line):
        chunk = values[i:i + per_line]
        out.write("    " + ", ".join(str(v) for v in chunk) + ",\n")
    out.write("};\n\n")


# 图标用 32 × 32 坐标系绘制，超采样后作为单通道蒙版嵌入程序。
def icon(name, size):
    import math
    k = 5
    im = Image.new('L', (32*k, 32*k))
    d = ImageDraw.Draw(im)

    def box(*coords):
        return tuple(round(c*k) for c in coords)

    def disk(x, y, r, color=255):
        d.ellipse(box(x-r, y-r, x+r, y+r), fill=color)

    def line(*points, w=2.4, color=255):
        d.line(box(*points), fill=color, width=round(k*w), joint='curve')
        for i in (0, -2):
            disk(points[i], points[i+1], w/2, color)

    def rect(x, y, a, b, r=2):
        d.rounded_rectangle(box(x, y, a, b), radius=k*r, outline=255, width=round(k*2.5))

    def rays(start, stop, angles):
        for a in angles:
            x, y = math.cos(math.radians(a)), math.sin(math.radians(a))
            line(16+x*start, 16+y*start, 16+x*stop, 16+y*stop)

    if name == 'sprout':
        d.polygon(box(15,18, 15,12, 17,8, 21,5, 25,4, 31,3, 30,10, 28,15, 24,18, 19,19), fill=255)
        d.polygon(box(15,22, 10,22, 6,20, 3,16, 1,10, 7,10, 11,11, 14,14), fill=255)
        line(15,28, 15,21, 18,16, 22,12, w=3)
        line(18,17, 25,10, w=1.5, color=0)
    elif name == 'temp':
        rect(11,2,21,24,5)
        disk(16,22,8); disk(16,22,5.4,0)
        line(16,12,16,22); disk(16,22,2.6)
        line(25,7,28,7); line(25,13,27,13)
    elif name == 'drop':
        disk(16,19,11); d.polygon(box(5,18,7,12,16,1,25,12,27,18),fill=255)
        disk(16,19,8.2,0); d.polygon(box(8,18,10,13,16,5,22,13,24,18),fill=0)
        line(11,19,12,22,14,23,w=2)
    elif name == 'sun':
        disk(16,16,7.8); disk(16,16,5.1,0); rays(11.5,14.5,range(0,360,45))
    elif name == 'lamp':
        disk(16,14,8.6); disk(16,14,6.4,0)
        d.rectangle(box(12,18,20,24),fill=0)
        line(10,19,12,22,12,24,20,24,20,22,22,19,w=2)
        line(13.5,28,18.5,28); line(16,23,16,17,13,14,w=1.8); line(16,17,19,14,w=1.8)
        rays(12,14,[-165,-130,-90,-50,-15])
    elif name == 'bell':
        d.arc(box(7,6,25,24),180,360,fill=255,width=11)
        line(8,15,8,18,5,23,27,23,24,18,24,15,w=2.2)
        line(16,4,16,6); d.arc(box(12,21,20,29),15,165,fill=255,width=11)
        for x, a in [(16,198),(16,306)]:
            d.arc(box(x-14,1,x+14,29),a,a+36,fill=255,width=10)
    elif name == 'strip':
        rect(2,11,30,22,3)
        for x in (8,16,24):
            disk(x,16.5,1.8)
        for y, dy in [(7,-3),(26,3)]:
            for x in (8,16,24):
                line(x,y,x+(x-16)/5,y+dy,w=2)
    elif name == 'fan':
        blade = Image.new('L', im.size)
        b = ImageDraw.Draw(blade)
        b.ellipse(box(10,2,21,10), fill=255)
        b.polygon(box(10,6,20,7,17,16,14,16),fill=255)
        for a in range(0,360,90):
            part = blade.rotate(a); im.paste(255,mask=part)
        disk(16,16,5.5,0); disk(16,16,3.6)
    elif name == 'grid':
        for x in (3,18):
            for y in (3,18):
                rect(x,y,x+11,y+11,3)
    elif name == 'chart':
        rect(2,3,30,29,6)
        for x, y in ((10,17),(16,10),(22,14)):
            line(x,22,x,y,w=2.8)
    elif name == 'user':
        disk(16,11,5.6)
        d.pieslice(box(4,18,28,40),180,360,fill=255)
    elif name == 'lock':
        d.arc(box(9,4,23,24),180,360,fill=255,width=round(k*2.8))
        d.rounded_rectangle(box(5,14,27,29),radius=k*3,fill=255)
        disk(16,20.5,2.5,0)
        d.rectangle(box(15,21,17,26),fill=0)
    return im.resize((size,size), Image.Resampling.LANCZOS)


def landscape():
    # 温室、远山与田垄。只在构建时绘制，左缘淡入顶栏底色。
    k, w, h = 4, 250, 108
    bg = '#103f37'
    im = Image.new('RGB', (w*k,h*k), bg)
    d = ImageDraw.Draw(im)

    def coords(points):
        return [round(p*k) for p in points]

    def poly(color, *points):
        d.polygon(coords(points), fill=color)

    def stroke(color, *points, width=1.4):
        d.line(coords(points), fill=color, width=round(width*k), joint='curve')

    def oval(color, *points):
        d.ellipse(coords(points), fill=color)

    oval('#ffcf77',170,10,205,45)
    for x,y in [(48,32),(65,23),(217,18)]:
        stroke('#9ac9a7',x,y,x+5,y+3,x+10,y-1)
    oval('#216253',-40,47,134,126)
    oval('#2c705b',118,35,312,143)
    oval('#418568',-37,64,187,130)
    for x,y in [(67,49),(79,41),(201,39),(218,28),(233,46)]:
        oval('#68aa78',x,y,x+13,84)
        stroke('#225c4b',x+6,y+12,x+6,81)
    # 两坡屋面和玻璃分格
    poly('#94d9ae',83,53,112,30,177,30,204,53,204,81,83,81)
    poly('#498f79',112,30,177,30,204,53,141,53)
    poly('#357b68',141,53,204,53,204,81,141,81)
    for x in range(112,178,16):
        stroke('#b9edc9',x,30,x+29,53,x+29,81)
    stroke('#e0f6bf',80,54,112,29,177,29,207,54,width=2)
    stroke('#e0f6bf',112,29,141,53,141,81,width=2)
    stroke('#e0f6bf',83,53,205,53,width=2)
    stroke('#e0f6bf',83,53,83,81); stroke('#e0f6bf',83,65,204,65)
    stroke('#e0f6bf',112,30,112,53); stroke('#e0f6bf',96,43,127,43)
    poly('#205949',103,81,103,57,121,57,121,81)
    stroke('#e0f6bf',102,80,102,56,122,56,122,80,width=2)
    stroke('#e0f6bf',112,56,112,80)
    for x,y,r in [(53,78,13),(72,74,12),(85,79,9),(195,78,10),(210,74,13),(225,73,9),(241,72,15)]:
        oval('#589e59',x-r,y-r,x+r,y+r)
    oval('#add870',-9,77,325,164)
    for x in range(-120,410,41):
        start = 130+(x-130)*.26
        poly('#348061',start,81,start+6,81,x+26,110,x,110)
    oval('#246952',-56,82,137,156); oval('#175444',-60,90,118,161)
    oval('#21614a',156,84,345,162); oval('#164e40',178,91,331,166)
    im = im.resize((w,h),Image.Resampling.LANCZOS)
    fade = Image.new('L',(w,1))
    fade.putdata([min(255, x*4) for x in range(w)])
    return Image.composite(im,Image.new('RGB',(w,h),bg),fade.resize((w,h)))


def main():
    font_path = sys.argv[1] if len(sys.argv) > 1 else None
    if font_path is None:
        for cand in FONT_CANDIDATES:
            if os.path.exists(cand):
                font_path = cand
                break
    if font_path is None or not os.path.exists(font_path):
        print("error: 找不到中文字体文件，请传入字体路径", file=sys.stderr)
        sys.exit(1)

    all_chars = collect_chars()
    non_ascii = sorted(ch for ch in all_chars if ord(ch) > 127)
    print("font:", font_path)
    print("chars total=%d non_ascii=%d" % (len(all_chars), len(non_ascii)))
    print("non_ascii:", "".join(non_ascii))

    tables = []
    for size, name, include_non_ascii in SIZES:
        chars = all_chars if include_non_ascii else set("0123456789.-:")
        glyphs, blob = build_table(font_path, size, chars)
        tables.append((size, name, glyphs, blob))
        print("%s: %d glyphs, %d bytes bitmap" % (name, len(glyphs), len(blob)))

    icons = {'sprout':34, 'temp':22, 'drop':22, 'sun':22, 'lamp':36,
             'bell':36, 'strip':36, 'fan':36, 'grid':24, 'chart':24,
             'user':22, 'lock':22}
    scene = landscape()
    header_path = os.path.join(SRC_DIR, "font_data.h")
    with open(header_path, "w", encoding="utf-8", newline="\n") as h:
        h.write("/* 由 tools/gen_font.py 自动生成，请勿手改。 */\n")
        h.write("#ifndef FONT_DATA_H\n#define FONT_DATA_H\n\n#include <stdint.h>\n\n")
        h.write("typedef struct {\n")
        h.write("    uint32_t cp;\n")
        h.write("    uint8_t adv;\n")
        h.write("    uint8_t w;\n")
        h.write("    uint8_t h;\n")
        h.write("    int8_t left;\n")
        h.write("    int8_t top;\n")
        h.write("    uint32_t offset;\n")
        h.write("} Glyph;\n\n")
        for size, name, glyphs, blob in tables:
            h.write("extern const Glyph %s_glyphs[];\n" % name)
            h.write("extern const int %s_count;\n" % name)
            h.write("extern const unsigned char %s_data[];\n" % name)
        h.write("typedef struct { int size; const unsigned char *mask; } Icon;\n")
        for name in icons:
            h.write("extern const Icon icon_%s;\n" % name)
        h.write("#define SCENE_W %d\n#define SCENE_H %d\n" % scene.size)
        h.write("extern const unsigned char scene_rgb[];\n")
        h.write("\n#endif\n")

    source_path = os.path.join(SRC_DIR, "font_data.c")
    with open(source_path, "w", encoding="utf-8", newline="\n") as c:
        c.write("/* 由 tools/gen_font.py 自动生成，请勿手改。 */\n")
        c.write('#include "font_data.h"\n\n')
        for size, name, glyphs, blob in tables:
            c.write("const Glyph %s_glyphs[] = {\n" % name)
            for cp, adv, w, h, left, top, offset in glyphs:
                c.write("    {0x%X, %d, %d, %d, %d, %d, %d},\n" % (cp, adv, w, h, left, top, offset))
            c.write("};\n")
            c.write("const int %s_count = %d;\n" % (name, len(glyphs)))
            c.write("const unsigned char %s_data[] = {\n" % name)
            for i in range(0, len(blob), 20):
                c.write("    " + ",".join(str(b) for b in blob[i:i + 20]) + ",\n")
            if len(blob) == 0:
                c.write("    0\n")
            c.write("};\n\n")

        for name, size in icons.items():
            write_c_array(c, "unsigned char", "mask_"+name, icon(name,size).tobytes(), 24)
            c.write("const Icon icon_%s = {%d, mask_%s};\n" % (name,size,name))
        write_c_array(c, "unsigned char", "scene_rgb", scene.tobytes(), 24)

    print("written:", header_path)
    print("written:", source_path)


if __name__ == "__main__":
    main()
