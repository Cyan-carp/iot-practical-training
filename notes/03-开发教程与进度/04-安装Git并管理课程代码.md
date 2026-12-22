---
status: 草稿
scope: 可选章节：安装 Git、配置身份与提交课程代码（推荐但非必需）
updated: 2026-12-21
---

# 04 安装 Git 并管理课程代码（可选）

> 可选推荐章节，课程未强制要求；不做不影响后续章节。课程另有提交要求时，以课程要求为准。

## 学习目标

- 安装 Git，配置提交身份。
- 初始化仓库、忽略编译产物并完成一次提交。
- 了解 `dubious ownership` 与 `safe.directory`（仅特定场景需要）。

## 前置条件

- 已完成 [03-编译运行Hello-World示例](03-编译运行Hello-World示例.md)。
- 课程目录 `<COURSE_DIR>` 下已有 `src/hello.c` 与 `src/.vscode/`。

## 操作步骤

1. 安装 Git：

   ```bash
   sudo apt update
   sudo apt install -y git
   git --version
   ```

2. 配置提交身份（用本人的姓名与邮箱，按课程要求可替换）：

   ```bash
   git config --global user.name "<姓名>"
   git config --global user.email "<邮箱>"
   ```

3. 进入课程目录并初始化仓库；若课程已提供仓库，按课程说明获取后直接进入目录即可：

   ```bash
   cd <COURSE_DIR>
   git init -b main
   ```

   本章约定仓库根为 `<COURSE_DIR>`，`src/` 位于仓库根下。

4. 在 `<COURSE_DIR>/.gitignore` 写入，忽略编译产物：

   ```text
   /src/hello
   /src/hello_arm
   ```

5. 暂存并提交：

   ```bash
   git status
   git add .gitignore src/hello.c src/.vscode
   git commit -m "feat: 添加 hello 示例"
   git status --short --branch
   ```

   最后一行只剩分支名（如 `## main`）表示工作区干净。

6. 可选：课程要求推送远程仓库时：

   ```bash
   git remote add origin <远程仓库地址>
   git push -u origin main
   ```

## 验收标准

- `git --version` 输出版本号。
- `user.name` 与 `user.email` 为设置值。
- `git status --short --branch` 输出类似 `## main`。
- `git ls-files` 列出 `src/hello.c`、`.gitignore`、`src/.vscode/` 配置，但不含 `src/hello`。

## 常见问题

- **是否必须使用 Git**：不是，属于推荐的工程习惯，按课程要求决定。
- **`detected dubious ownership`**：目录属主与当前用户不一致时出现（如共享文件夹、U 盘或其他用户复制的目录）。确认目录可信后：

  ```bash
  git config --global --add safe.directory <COURSE_DIR>
  ```

- **身份不正确**：用 `git config --global --list` 检查并重新设置。
- **sudo 提示输入密码**：按提示输入即可，不要把密码写入命令行或脚本。

## 参考与进度

进度与决策见 [06-开发进度与决策记录](06-开发进度与决策记录.md)。
