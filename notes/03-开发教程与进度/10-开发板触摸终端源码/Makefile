CC = arm-linux-gcc
CFLAGS ?= -Wall -O2 -pthread
SRCS := src/main.c src/gfx.c src/touch.c src/bemfa.c src/font_data.c
HDRS := src/gfx.h src/touch.h src/bemfa.h src/font_data.h

.PHONY: all clean font

all: build/app

build/app: $(SRCS) $(HDRS) | build
	$(CC) $(CFLAGS) $(SRCS) -o build/app -lpthread

build:
	mkdir -p build

# 修改界面文案后重新扫描源码字符并生成点阵字库（需本机 Python + Pillow）
font:
	python tools/gen_font.py

clean:
	rm -f build/app
