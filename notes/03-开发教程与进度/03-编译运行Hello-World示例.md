---
status: 草稿
scope: 第三章：建立代码目录、编译运行 Hello World 与调试配置
updated: 2026-12-21
---

# 03 编译运行 Hello World 示例

本章不依赖 Git；需要版本管理时，完成本章后再看可选章节 [04](04-安装Git并管理课程代码.md)。

## 学习目标

- 在课程目录的 `src` 下写出第一个 C 程序。
- 配置一键编译运行与调试。
- 区分源码与编译产物。

## 前置条件

- 已完成 [02-配置SSH与远程开发环境](02-配置SSH与远程开发环境.md)。
- 虚拟机已安装 `build-essential`、`gdb` 与 `file`。
- 已能用 VS Code Remote-SSH 连接虚拟机。

## 操作步骤

1. 新建代码目录（本教程用 `<COURSE_DIR>` 指代课程目录）：

   ```bash
   mkdir -p <COURSE_DIR>/src
   cd <COURSE_DIR>/src
   ```

2. 在 VS Code 中选择「文件 → 打开文件夹」，打开 `<COURSE_DIR>/src`。后续配置中的 `${workspaceFolder}` 即此目录。

3. 在 `src` 下新建 `hello.c`：

   ```c
   #include <stdio.h>

   int main(void) {
       printf("Hello, World!\n");
       return 0;
   }
   ```

4. 命令行编译运行：

   ```bash
   gcc -g -Wall -Wextra -o hello hello.c
   ./hello
   ```

   应输出 `Hello, World!`。

5. 配置默认生成任务，写入 `<COURSE_DIR>/src/.vscode/tasks.json`：

   ```json
   {
       "version": "2.0.0",
       "tasks": [
           {
               "label": "gcc: 编译 hello",
               "type": "shell",
               "command": "gcc",
               "args": ["-g", "-Wall", "-Wextra", "-o", "hello", "hello.c"],
               "options": { "cwd": "${workspaceFolder}" },
               "group": "build",
               "problemMatcher": ["$gcc"]
           },
           {
               "label": "gcc: 编译并运行 hello",
               "type": "shell",
               "command": "bash",
               "args": ["-c", "gcc -g -Wall -Wextra -o hello hello.c && ./hello"],
               "options": { "cwd": "${workspaceFolder}" },
               "group": { "kind": "build", "isDefault": true },
               "problemMatcher": ["$gcc"]
           }
       ]
   }
   ```

   按 `Ctrl+Shift+B` 触发默认任务，终端应输出 `Hello, World!`。

6. 配置调试，写入 `<COURSE_DIR>/src/.vscode/launch.json`：

   ```json
   {
       "version": "0.2.0",
       "configurations": [
           {
               "name": "gcc: 调试 hello",
               "type": "cppdbg",
               "request": "launch",
               "program": "${workspaceFolder}/hello",
               "args": [],
               "stopAtEntry": false,
               "cwd": "${workspaceFolder}",
               "environment": [],
               "externalConsole": false,
               "MIMode": "gdb",
               "miDebuggerPath": "/usr/bin/gdb",
               "setupCommands": [
                   {
                       "description": "Enable pretty-printing for gdb",
                       "text": "-enable-pretty-printing",
                       "ignoreFailures": true
                   }
               ],
               "preLaunchTask": "gcc: 编译 hello"
           }
       ]
   }
   ```

   在 `main` 行左侧设置断点，按 `F5` 启动调试，应停在断点并可单步执行。命令行验证方式：`gdb -batch -ex "break main" -ex "run" -ex "continue" ./hello`。

## 验收标准

- `./hello` 输出 `Hello, World!`。
- `Ctrl+Shift+B` 触发默认任务并输出 `Hello, World!`。
- `launch.json` 是合法 JSON，`F5` 能停在 `main` 断点（或 gdb 命令正常命中并运行）。
- 能区分 `hello.c` 与编译产物 `hello`。

## 常见问题

- **`Ctrl+Shift+B` 无反应**：确认工作区是 `<COURSE_DIR>/src`，且 `tasks.json` 中 `isDefault` 为 true；也可从菜单「终端 → 运行生成任务」触发。
- **调试无法启动**：确认 `program` 为 `${workspaceFolder}/hello`、`preLaunchTask` 与 `gcc: 编译 hello` 完全一致，远程窗口已安装 C/C++ 扩展，`gdb --version` 正常。
- **修改代码后结果没变**：确认在 `src` 下编译且命令无报错。

## 参考与进度

进度与决策见 [06-开发进度与决策记录](06-开发进度与决策记录.md)。
