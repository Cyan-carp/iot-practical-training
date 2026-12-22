---
status: 草稿
scope: 第五章：ARM 交叉编译工具链安装、运行库配置与验证
updated: 2026-12-21
---

# 05 配置 ARM 交叉编译工具链

## 学习目标

- 在 x86 Linux 上配置可生成 ARM 程序的交叉编译工具链。
- 验证产物架构，理解交叉编译与烧录的区别。
- 处理老工具链缺少运行库的问题。

## 前置条件

- 已完成 [01-从零搭建本地虚拟机与Linux环境](01-从零搭建本地虚拟机与Linux环境.md) 与 [03-编译运行Hello-World示例](03-编译运行Hello-World示例.md)。
- 已获取工具链压缩包 `<PACKAGE>`。工具链解压后的目录用 `<TOOLCHAIN_DIR>` 指代。
- 压缩包在本机时，先复制到虚拟机：

  ```bash
  scp <PACKAGE> <student>@<VM_IP>:~/
  ```

## 操作步骤

1. 查看压缩包顶层路径并解压：

   ```bash
   tar -tf <PACKAGE> | head
   sudo tar -xf <PACKAGE> -C /
   ```

   压缩包顶层通常为 `usr/local/arm/...`，解压后比如 `<TOOLCHAIN_DIR>/usr/bin/arm-linux-gcc`（示例 `<TOOLCHAIN_DIR>` 为 `/usr/local/arm/5.4.0`）。若顶层路径不同，按实际解压位置调整。

2. 把工具链加入 PATH，在 `~/.bashrc` 末尾追加：

   ```bash
   export PATH=$PATH:<TOOLCHAIN_DIR>/usr/bin
   ```

   执行 `source ~/.bashrc` 或打开新终端。

3. 检查版本：

   ```bash
   arm-linux-gcc -v
   ```

   能看到版本与目标平台（如 `arm-none-linux-gnueabi`）说明命令可调用。

4. 实际编译验证，不能只看 `-v`：

   ```bash
   cd <COURSE_DIR>/src
   arm-linux-gcc -o hello_arm hello.c
   ```

   若报 `libmpfr.so.4: cannot open shared object file`，按下一步处理；编译成功则跳到第 6 步。

5. 处理缺失运行库。先确认工具链自带该库：

   ```bash
   ls <TOOLCHAIN_DIR>/usr/lib/libmpfr.so.4
   ```

   加入动态库搜索路径（不要用系统的 `libmpfr.so.6` 软链成 `.so.4`，ABI 不兼容）：

   ```bash
   echo '<TOOLCHAIN_DIR>/usr/lib' | sudo tee /etc/ld.so.conf.d/arm-toolchain.conf
   sudo ldconfig
   ldconfig -p | grep 'libmpfr.so.4'
   ```

   `sudo` 按提示输入密码即可。`ldconfig -p` 中该库路径应位于 `<TOOLCHAIN_DIR>/usr/lib`。

6. 重新编译并验证架构：

   ```bash
   arm-linux-gcc -o hello_arm hello.c
   file hello_arm
   ```

   输出应类似 `ELF 32-bit LSB executable, ARM, EABI5 ...`。若提示没有 `file`，先 `sudo apt install -y file`。直接执行 `./hello_arm` 会报无法执行二进制文件/格式错误，属预期。

## 验收标准

- `arm-linux-gcc -v` 显示版本与目标平台。
- `arm-linux-gcc -o hello_arm hello.c` 成功，`file hello_arm` 显示 ARM 与 EABI5。
- 若触发步骤 5，`ldconfig -p | grep 'libmpfr.so.4'` 指向 `<TOOLCHAIN_DIR>/usr/lib`。
- 在 x86 虚拟机执行 `./hello_arm` 报格式错误；能说明交叉编译与烧录是不同阶段。

## 常见问题

- **`-v` 正常但编译失败**：`-v` 不调用完整编译链，必须实测编译。
- **缺 `libmpfr.so.4`**：用工具链自带库 + `ld.so.conf.d` + `ldconfig`，不要软链系统 `.so.6`。
- **`sudo tee` 写配置文件失败**：直接运行并在终端输入密码，不要把密码写在命令行或脚本中。
- **交叉编译与烧录的区别**：交叉编译是在 x86 上生成 ARM 可执行文件；烧录是把程序或系统镜像写入开发板存储，两者是不同阶段。

## 参考与进度

进度与决策见 [06-开发进度与决策记录](06-开发进度与决策记录.md)。
