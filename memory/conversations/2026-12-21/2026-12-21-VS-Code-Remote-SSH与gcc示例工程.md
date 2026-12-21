# 2026-12-21 VS Code Remote-SSH 与 gcc 示例工程

## 任务与范围

- 目标：完成 Windows 主机通过 VS Code Remote-SSH 连接本地 VMware Workstation 17 中的 Ubuntu 22.04.4 LTS 虚拟机（用户 `gec`，主机名 `gec-ubuntu`），并在 VS Code 里用 gcc 编译、运行 C 程序。
- 范围：仅操作本机 Windows、`C:\Users\23103\.ssh\config`、VS Code 用户设置与本地 VMware 虚拟机；未触碰 PVE 上的 VM117（生产）或 VM119。

## 结论与交付

- 虚拟机 NAT IP 为 `192.168.253.128/24`；在虚拟机内由所有者输入密码执行安装后，`openssh-server` 已安装并 active。
- `/home/gec/.ssh/authorized_keys` 已写入本机 `id_ed25519.pub`（权限 700/600）；Windows `~/.ssh/config` 新增 `Host ubuntu-vm`；免密登录可用，服务端仍提供 `password` 认证方式。
- VS Code 设置新增 `remote.SSH.remotePlatform.ubuntu-vm = "linux"` 与 `remote.SSH.connectTimeout = 120`。
- 远程扩展 `ms-vscode.cpptools@1.35.6`（linux-x64）已安装到虚拟机 `/home/gec/.vscode-server/extensions`；VS Code 自动安装 `ms-ceintl.vscode-language-pack-zh-hans`；Windows 本机误装的 `cpptools` 已卸载。
- 虚拟机 `/home/gec/gcc-demo/` 已创建 `hello.c`、`.vscode/tasks.json`、`.vscode/launch.json`，并通过 gcc 编译生成 `hello`；默认生成任务输出 `Hello, World!`。
- 正式记录：[本地 VMware Ubuntu 与 VS Code 远程 C 开发环境](../../../notes/01-环境与服务器接入/02-本地VMware-Ubuntu与VS-Code远程C开发环境.md)；当前状态已回写 [当前系统状态](../../../notes/00-当前系统状态.md)。

## 验证结果

- `ssh ubuntu-vm` 免密执行：`gec-ubuntu` / `gec` / gcc 11.4.0 / `ssh active`；虚拟机上 `ens33 UP 192.168.253.128/24`。
- 密码认证保留探测：`ssh -o PubkeyAuthentication=no -o PreferredAuthentications=password ubuntu-vm true` 返回 `Permission denied (publickey,password).`，说明服务端同时提供两种认证方式。
- 命令行编译运行：`gcc -g -Wall -Wextra -o hello hello.c && ./hello` 输出 `Hello, World!`。
- VS Code 界面：远程窗口标题 `hello.c - gcc-demo [SSH: ubuntu-vm] - Visual Studio Code`，状态栏显示 `SSH: ubuntu-vm`；菜单 `终端 → 运行生成任务...`（等价默认任务 `Ctrl+Shift+B`）执行 `bash -c 'gcc -g -Wall -Wextra -o hello hello.c && ./hello'`，终端输出 `Hello, World!`；打开 `hello.c` 后 C/C++ 扩展提示已加载。
- 调试相关：`.vscode/launch.json` JSON 合法；`gdb -batch -ex "break main" -ex "run" -ex "continue" ./hello` 命中断点并输出 `Hello, World!`；图形界面 F5 未单独触发。
- 截图证据：`%TEMP%\vscode-build-verified.png`、`%TEMP%\vscode-final-evidence2.png`（打开 `hello.c` 的最终验收画面）。
- 文档检查：`python tools/check_docs.py --root . --config tools/docs-governance.json` → `Document checks passed.`（退出码 0）。

## 坑与处理

- 虚拟机后台 `unattended-upgr` 持有 apt 锁导致 `openssh-server` 安装失败；改用等待锁释放循环后安装成功，未手动删除锁文件。
- VS Code 首次连接默认 12 秒超时，首次 Server 引导超过该时间；增大 `remote.SSH.connectTimeout` 后连接成功。
- VS Code 1.151.1 CLI 的 `code --remote ssh-remote+ubuntu-vm --install-extension` 实测忽略远程目标，把 `cpptools` 装到了 Windows 本机；改用远程 Server `code-server --extensions-dir ... --install-extension` 安装，并卸载本机误装。
- VS Code 远程窗口被恢复/移动到主屏外（坐标在 1536 宽主屏之外），导致界面“消失”；将窗口移回/最大化后正常。
- 本机模拟发送 `Ctrl+Shift+B` 时被微信表情面板截获；改用 VS Code 菜单 `终端 → 运行生成任务...` 实际执行并验证。`launch.json` 已写入且 JSON 合法，F5 图形调试未单独触发。

## 补充：主机共享目录与共享目录内 gcc 验证（2026-12-21）

- 配置：VMware Workstation 17 共享文件夹 `iot-workspace` → 主机 `C:\Users\23103\Desktop\2026.12物联网实训`（读写均开，`sharedFolder0` 对应 `.vmx` 配置）；`vmware-hgfsclient` 输出 `iot-workspace`。
- 虚拟机内挂载：
  - `/mnt/hgfs/iot-workspace`：open-vm-tools 自动挂载（root 进程 `vmhgfs-fuse .host:/ /mnt/hgfs -o subtype=vmhgfs-fuse,allow_other`），内容与主机工作区一致；`/etc/fstab` 中该行当前被注释。
  - `/home/gec/host-project`：同源挂载；已持久化为用户级 systemd 服务 `~/.config/systemd/user/host-project-mount.service`（enabled），登录后若未挂载则执行 `vmhgfs-fuse .host:/iot-workspace /home/gec/host-project -f`；因 `sudo` 需密码未改 `/etc/fstab`；`Linger=no`，`gec` 登录后生效。
- 持久化验证：`systemctl --user is-enabled host-project-mount.service` → `enabled`；`restart` 后 `ExecStart` 退出码 0（当前已有挂载，`mountpoint -q` 跳过）；单元文件曾因 PowerShell 管道带入 CRLF，已 `tr -d '\r'` 修正；未实际重启虚拟机验证。
- 验证：在两处共享目录分别写临时 `t.c`，执行 `gcc -Wall -Wextra -o t t.c && ./t` 均成功（输出 `shared gcc ok` / `host-project gcc ok`，退出码 0）；临时测试目录已用 `rm -rf` 删除，主机工作区无 `_share*` 残留。
- 正式记录已同步：[本地 VMware Ubuntu 与 VS Code 远程 C 开发环境](../../../notes/01-环境与服务器接入/02-本地VMware-Ubuntu与VS-Code远程C开发环境.md)、[当前系统状态](../../../notes/00-当前系统状态.md)；`check_docs.py` 检查结果见本轮交付回执。
- 坑：`cat` 写入的文件经共享层显示为 `root` 属主、`rwxrwxrwx`；PowerShell 用管道向 `ssh` 传 bash 脚本时首行会带 UTF-8 BOM、行尾带 CRLF 导致首条命令报错或参数带 `\r`，需在脚本前留空行并对写入 Linux 的配置文件执行 `tr -d '\r'`；`/home/gec/host-project` 当时被 VS Code Server 工作进程占用无法卸载，故未改符号链接而采用用户级 systemd 服务。

## 补充：项目技能注册与 Git 初始化（2026-12-21）

- 已把 `skills/工程协作/` 下 4 个技能完整复制到 `.codebuddy/skills/<名字>/`（`maintain-engineering-docs`、`verify-engineering-deliverables`、`separate-development-environments`、`prepare-public-repository`），供 IDE 自动发现；已更新 `skills/README.md`、`AGENTS.md` 说明两边同步。
- 已新增 `.gitignore`：排除 `/VMware17/`、`/VMware17.zip`、`/openssh/`、`/openssh.tar.bz` 及 `.codebuddy` 运行态数据（保留 `.codebuddy/skills/`）。
- 已初始化 Git 仓库（`main` 分支）并做初始提交；提交只包含文档、记忆、技能与工具脚本，不包含大体积安装包。
- 已同步更新 `notes/00-当前系统状态.md`、`notes/02-工程规范与治理/01-文档治理方案.md`、`memory/project-memory.md` 中“尚未初始化 Git”的旧状态。

## 补充：工作区整理（2026-12-21）

- 根目录接入说明重命名为 `home-dev接入说明.md`（标题改为 `# home-dev 接入说明（跳板与开发虚拟机）`）；已同步更新全部索引、正文链接、`AGENTS.md`、`memory/project-memory.md`、`memory/workbuddy-collaboration.md` 中的引用，历史对话记忆保留原记录。
- 已删除工作区 `Ubuntu开发机远程桌面.lnk`（所有者改用本机 VMware 虚拟机）；`tools/launch-ubuntu-rdp.ps1` 保留；已更新 `notes/00-当前系统状态.md` 与 `home-dev接入说明.md` 的说明。
- 已将 `VMware Workstation Pro.lnk` 从工作区根目录移动到 `C:\Users\23103\Desktop\`。
- `python tools/check_docs.py --root . --config tools/docs-governance.json` → `Document checks passed.`。

## 剩余事项

- 虚拟机 NAT IP 为 DHCP 当前分配，重启后若变化需同步 `Host ubuntu-vm` 的 `HostName`。
- `/home/gec/host-project` 依赖用户级服务，`gec` 登录后自动挂载；待所有者重启虚拟机实测确认。最稳定入口为 `/mnt/hgfs/iot-workspace`。
- 可选：用户在 VS Code 中按 F5 或点击“运行和调试”验证 `launch.json` 调试入口；需要时可把本环境事实提名写入 `memory/project-memory.md`（待所有者确认）。
