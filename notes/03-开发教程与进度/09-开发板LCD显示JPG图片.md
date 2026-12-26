---
status: 草稿
scope: 第九章：Linux Framebuffer 与 libjpeg 在开发板 LCD 上显示 JPG 图片
updated: 2026-12-26
---

# 09 开发板 LCD 显示 JPG 图片

本章以 800×480、32 位色深的开发板 LCD（Framebuffer 设备 `/dev/fb0`）为例，用 libjpeg 解码 JPG 文件并把 RGB 像素写入帧缓冲显示。示例路径、开发板地址与登录用户均为占位示例，按实际环境替换。本章依据课程第六天笔记整理，已在本机开发板按此流程实际显示图片（步骤中“运行”已实测；干净环境完整试跑待补测，状态保持 `草稿`）。

## 学习目标

- 理解 LCD 像素、分辨率、色深与 Linux Framebuffer 的关系：向映射后的帧缓冲内存写像素，屏幕立即刷新。
- 用 `open` + `mmap` 映射 `/dev/fb0`，按 `ARGB8888`（每像素 4 字节）写入 RGB 颜色。
- 掌握 libjpeg 解码流程：打开文件、创建/关联解码对象、读文件头、逐行读取扫描行、转成 RGB 写入帧缓冲、释放资源。
- 用 `arm-linux-gcc` 指定头文件与库路径交叉编译，并处理板端运行时的动态库依赖。

## 前置条件

- 已完成 [05-配置ARM交叉编译工具链](05-配置ARM交叉编译工具链.md)，`arm-linux-gcc` 可正常编译。
- 开发板可启动进入 Linux 并登录（串口或 SSH 任选）；已确认 `/dev/fb0` 存在；屏幕分辨率为 800×480、32 位色深。
- 获取课程提供的 libjpeg 资料（`jpegsrc.v9f.tar.gz` 或已准备好的 `include/` 与 `lib/` 目录）以及一张 JPG 图片。
- 本机安装 Python Pillow（仅当图片尺寸需要缩放时使用）：`python3 -m pip install pillow`。

## 操作步骤

1. 约定占位符，后续命令中的尖括号内容按实际值替换：

   | 占位符 | 含义 | 示例格式 |
   | --- | --- | --- |
   | `<COURSE_DIR>` | 课程工程目录 | 自定义路径 |
   | `<BOARD_USER>` | 开发板登录用户 | 如 `root` |
   | `<BOARD_IP>` | 开发板 IP 地址 | 按实际网络配置 |

2. 建立工程目录，把 libjpeg 头文件与库放到工程内：

   ```bash
   mkdir -p <COURSE_DIR>/day06/{include,lib,src,assets,build}
   cp -r <LIBJPEG_DIR>/include/* <COURSE_DIR>/day06/include/
   cp -r <LIBJPEG_DIR>/lib/* <COURSE_DIR>/day06/lib/
   ```

   目录结构：

   ```text
   day06/
   ├── include/            # jpeglib.h 等头文件（-I 指定）
   ├── lib/                # libjpeg.so.9 等库文件（-L 指定）
   ├── src/main.c          # 源文件
   ├── assets/login.jpg    # 待显示图片
   ├── build/              # 编译产物
   └── Makefile
   ```

3. 准备显示图片 `assets/login.jpg`：

   - 程序按图片实际宽高逐像素写入帧缓冲，图片宽、高不能超过 800×480。
   - 尺寸超限时先等比缩放并居中放到 800×480 黑色画布（上下或左右留黑边），例如将 1080×461 的图片处理为 800×480：

     ```python
     from PIL import Image
     src = '<原始图片路径>.jpg'
     im = Image.open(src).convert('RGB')
     W, H = 800, 480
     scale = min(W / im.width, H / im.height)
     w, h = round(im.width * scale), round(im.height * scale)
     canvas = Image.new('RGB', (W, H), (0, 0, 0))
     canvas.paste(im.resize((w, h), Image.LANCZOS), ((W - w) // 2, (H - h) // 2))
     canvas.save('assets/login.jpg', 'JPEG', quality=90)
     ```

     处理后的 JPEG 文件放入 `assets/login.jpg`。

4. 编写 `src/main.c`（完整内容）：

   ```c
   #include <stdio.h>
   #include <sys/types.h>
   #include <sys/stat.h>
   #include <fcntl.h>
   #include <unistd.h>
   #include <sys/mman.h>
   #include <stdlib.h>

   #include "jpeglib.h"

   // LCD 设备驱动路径
   #define LCD_PATH "/dev/fb0"
   // LCD 显存大小（800×480×4 字节）
   #define LCD_MEM (800 * 480 * 4)

   // 解码 JPG 文件并显示到帧缓冲映射内存
   int read_JPEG_file(char *filename, unsigned int *lcd_mp, int start_x, int start_y)
   {
       struct jpeg_decompress_struct cinfo;
       struct jpeg_error_mgr jerr;
       FILE *infile;
       unsigned char *buffer;
       int row_stride;

       if ((infile = fopen(filename, "rb")) == NULL) {
           fprintf(stderr, "can't open %s\n", filename);
           return -1;
       }

       // 1. 创建解码对象并关联错误处理对象
       cinfo.err = jpeg_std_error(&jerr);
       jpeg_create_decompress(&cinfo);

       // 2. 指定数据源
       jpeg_stdio_src(&cinfo, infile);

       // 3. 读取 JPEG 文件头，获取图像宽高与分量数
       jpeg_read_header(&cinfo, TRUE);

       // 4. 可使用默认解码参数；此处不修改
       // 5. 开始解码
       jpeg_start_decompress(&cinfo);

       // 每行像素字节数（RGB 每像素 3 字节）
       row_stride = cinfo.output_width * cinfo.output_components;
       buffer = calloc(row_stride, 1);

       // 6. 逐行解码并转换为 0x00RRGGBB 写入 LCD 帧缓冲
       while (cinfo.output_scanline < cinfo.output_height) {
           jpeg_read_scanlines(&cinfo, &buffer, 1);

           for (size_t x = 0; x < cinfo.output_width; x++) {
               unsigned int data = (buffer[x * 3 + 0] << 16) |
                                   (buffer[x * 3 + 1] << 8) |
                                   buffer[x * 3 + 2];
               *(lcd_mp + start_y * 800 + start_x +
                 (cinfo.output_scanline - 1) * 800 + x) = data;
           }
       }

       // 7. 完成解码
       jpeg_finish_decompress(&cinfo);
       // 8. 释放解码对象与资源
       jpeg_destroy_decompress(&cinfo);

       fclose(infile);
       free(buffer);
       return 0;
   }

   int main(void)
   {
       // 1. 打开 LCD 设备文件
       int lcd_fd = open(LCD_PATH, O_RDWR);
       if (lcd_fd == -1) {
           perror("open lcd device error");
           return -1;
       }

       // 2. 映射帧缓冲内存，写内存即刷新屏幕
       unsigned int *lcd_mp = mmap(NULL, LCD_MEM,
                                   PROT_READ | PROT_WRITE,
                                   MAP_SHARED, lcd_fd, 0);

       // 3. 从当前工作目录读取 assets/login.jpg 并显示到左上角
       read_JPEG_file("assets/login.jpg", lcd_mp, 0, 0);

       // 4. 保持显示；Ctrl+C 退出
       while (1) {
       }

       close(lcd_fd);
       munmap(lcd_mp, LCD_MEM);
       return 0;
   }
   ```

   > 注意：示例未对图片宽高做边界检查，也没有把图片居中；超过 800×480 或尺寸不匹配的图片会写越界。请务必先按第 3 步处理图片。

5. 编写 `Makefile`（在 `<COURSE_DIR>/day06/Makefile`，命令前缩进为 Tab）：

   ```makefile
   app:
   	arm-linux-gcc src/main.c -o build/app -pthread -I./include -L./lib -ljpeg
   ```

6. 编译并确认产物架构：

   ```bash
   cd <COURSE_DIR>/day06
   make
   file build/app
   ```

   预期 `file` 输出包含 `ELF 32-bit LSB executable, ARM`，说明是在开发板上运行的 ARM 程序。

7. 把程序、图片与 libjpeg 动态库上传到开发板的 `/tmp`（内存盘）。不同开发板根分区可用空间不同，放在 `/tmp` 可避免写满根文件系统；开发板重启后 `/tmp` 会清空，需要重新上传：

   ```bash
   ssh <BOARD_USER>@<BOARD_IP> "mkdir -p /tmp/day06/assets /tmp/day06/lib"
   scp -O build/app <BOARD_USER>@<BOARD_IP>:/tmp/day06/
   scp -O assets/login.jpg <BOARD_USER>@<BOARD_IP>:/tmp/day06/assets/
   scp -O lib/libjpeg.so.9 <BOARD_USER>@<BOARD_IP>:/tmp/day06/lib/
   ```

   若本机 `scp` 使用 SFTP 子系统连接旧开发板失败，加 `-O` 走传统 SCP 协议（OpenSSH 9.0 及以上支持）；也可改用串口或支持 SCP 的终端工具传输。

8. 登录开发板运行（必须进入程序目录后再执行，因为程序按相对路径读取 `assets/login.jpg`）：

   ```bash
   ssh <BOARD_USER>@<BOARD_IP>
   cd /tmp/day06
   LD_LIBRARY_PATH=/tmp/day06/lib ./app
   ```

   板端 `/lib` 没有 `libjpeg.so.9` 时，用 `LD_LIBRARY_PATH` 指向库所在目录；若板端 `/lib` 空间充足，也可把 `libjpeg.so.9` 复制到 `/lib` 后直接运行 `./app`。程序运行后屏幕显示 `assets/login.jpg`，终端无报错；按 `Ctrl+C` 结束。

9. 更换图片重新显示：替换 `assets/login.jpg` 后重新上传到 `/tmp/day06/assets/login.jpg`，再执行第 8 步即可；无需重新编译。

## 验收标准

- `make` 成功生成 `build/app`，`file build/app` 显示为 ARM 32 位可执行文件。
- 开发板 `/tmp/day06/` 下存在 `app`、`assets/login.jpg`、`lib/libjpeg.so.9`；`md5sum` 与上传前一致。
- 在 `/tmp/day06` 下执行 `LD_LIBRARY_PATH=/tmp/day06/lib ./app` 后，开发板 LCD 正确显示 `assets/login.jpg` 的内容，无花屏、无越界、程序不崩溃。
- 将 `assets/login.jpg` 替换为另一张不超过 800×480 的 JPG 并重新上传运行，屏幕显示新图片。
- 不因缺少动态库报 `error while loading shared libraries: libjpeg.so.9`；`Ctrl+C` 可正常结束程序。

## 常见问题

- **运行报 `error while loading shared libraries: libjpeg.so.9: cannot open shared object file`**：动态库未被找到。把 `libjpeg.so.9` 放到 `/lib`，或按第 8 步设置 `LD_LIBRARY_PATH=<库目录>`。
- **屏幕花屏、错位、程序崩溃或只显示部分**：图片宽高超过 800×480，或输入不是标准 RGB JPEG。按第 3 步缩放并加黑边到 800×480 内；PNG 等其他格式需先转换为 JPG。
- **提示 `can't open assets/login.jpg`**：当前工作目录不是 `/tmp/day06`，或 `assets/login.jpg` 未上传到 `assets/` 目录。执行 `cd /tmp/day06 && ls -l assets/login.jpg` 检查。
- **提示 `open lcd device error`**：`/dev/fb0` 不存在或权限不足；检查设备节点 `ls -l /dev/fb0` 及板端 LCD 驱动是否加载。
- **`scp` 提示子系统或连接失败**：旧开发板 SFTP 路径可能不匹配，使用 `scp -O`；或改经串口传输小文件。
- **板端空间不足/重启后程序丢失**：根分区空间紧张时不要往 `/` 或 `/lib` 拷贝大文件；所有文件放在 `/tmp`，重启后重新上传。

## 参考与进度

本章依据课程第六天笔记（LCD 原理、Framebuffer、libjpeg 解码流程、工程编译与下载调试）整理，并在本机开发板上按“图片缩放适配 → 交叉编译 → 上传 `/tmp` → `LD_LIBRARY_PATH` 运行”完成实测。系统进度与决策见 [06-开发进度与决策记录](06-开发进度与决策记录.md)。
