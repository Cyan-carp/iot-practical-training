---
status: 现行
scope: 本地 VMware Ubuntu 虚拟机的 SSH、VS Code Remote-SSH、gcc 示例环境与主机共享目录
updated: 2026-12-23
---

# 本地 VMware Ubuntu 与 VS Code 远程 C 开发环境

本页记录 Windows 本机 VMware Workstation 17 中 Ubuntu 虚拟机的 SSH、VS Code Remote-SSH 与 gcc 示例工程现状。该环境独立于 PVE 开发虚拟机 VM119 `ubuntu-dev`；本次未操作 PVE 上的 VM117（生产）或 VM119。PVE 侧通道见 [服务器通道与核验记录](01-服务器通道与核验记录.md)。

## 环境与入口

| 项 | 当前值 |
| --- | --- |
| 虚拟机 | VMware Workstation 17，`D:\开发环境\ubuntu-22.04\ubuntu-22.04.vmx`，NAT 网络 |
| 系统/用户 | Ubuntu 22.04.4 LTS，内核 `6.8.0-124-generic`，主机名 `gec-ubuntu`，用户 `gec` |
| 虚拟机 IP | `192.168.253.128/24`（`ens33`，VMware NAT DHCP 当前租约） |
| SSH 服务 | `openssh-server` 已安装；`ssh` active，监听 `0.0.0.0:22` 与 `[::]:22` |
| SSH 免密 | 本机 `C:\Users\23103\.ssh\id_ed25519.pub` 已写入虚拟机 `/home/gec/.ssh/authorized_keys`（目录 700、文件 600） |
| Windows SSH 别名 | `C:\Users\23103\.ssh\config` 新增 `Host ubuntu-vm`：`HostName 192.168.253.128`、`User gec`、`IdentityFile ~/.ssh/id_ed25519`、`IdentitiesOnly yes` |
| 认证方式 | 公钥登录可用；服务端仍提供 `password` 认证（`ssh` 实测提示 `Permission denied (publickey,password)`）；未修改 `/etc/ssh/sshd_config` 默认值 |
| VS Code | 实测已自动更新为 1.151.1（任务开始时 CLI 显示 1.148.0）；Remote-SSH 0.128.0；本机未安装 `ms-vscode.cpptools` |
| Remote-SSH 设置 | `remote.SSH.remotePlatform.ubuntu-vm = "linux"`；`remote.SSH.connectTimeout = 120` |
| 远程扩展 | 虚拟机 `/home/gec/.vscode-server/extensions`：`ms-vscode.cpptools@1.35.6`（linux-x64），以及 VS Code 自动同步的 `ms-ceintl.vscode-language-pack-zh-hans@1.148.2026121910` |
| 示例工程 | 当前以工作区 `src/` 为准：`hello.c`、物联网云平台 TCP 接入示例 `tcp_client.c`（多线程订阅/周期发布/心跳，私钥从 `.env` 或环境变量读取）、`.vscode/tasks.json`、`.vscode/launch.json`；早期本地演示目录 `/home/gec/gcc-demo/` 共享目录挂载后已不再使用（未删除，待清理） |
| 主机共享目录 | VMware 共享文件夹 `iot-workspace` → 主机 `C:\Users\23103\Desktop\2026.12物联网实训`（读写）；虚拟机内自动挂载 `/mnt/hgfs/iot-workspace`；`/home/gec/host-project` 由用户级 systemd 服务 `hgfs-workspace.service` 在 `gec` 登录后自动同源挂载 |
| ARM 交叉编译工具链 | `/usr/local/arm/5.4.0`（GCC 5.4.0，Buildroot 2016.11）；目标 `arm-none-linux-gnueabi`（Cortex-A15、软浮点、AAPCS、POSIX 线程，支持 C/C++/Fortran）；`arm-linux-gcc` 在 PATH；运行时库路径经 `/etc/ld.so.conf.d/arm-toolchain.conf` 指向工具链自带 `libmpfr.so.4` |

## 示例工程与 VS Code 任务

当前示例工程位于工作区 `src/`（经共享目录在虚拟机内可见）；虚拟机本地的 `/home/gec/gcc-demo/` 为早期独立演示目录，共享目录挂载后已不再使用，其配置仅作历史参考，待清理。

- `hello.c`：`printf("Hello, World!\n");`
- `.vscode/tasks.json`：
  - `gcc: 编译 hello`：`gcc -g -Wall -Wextra -o hello hello.c`
  - `运行 hello`：`./hello`，依赖 `gcc: 编译 hello`
  - `gcc: 编译并运行 hello`（默认生成任务，`Ctrl+Shift+B`）：`bash -c "gcc -g -Wall -Wextra -o hello hello.c && ./hello"`
- `.vscode/launch.json`：`cppdbg` 配置 `gcc: 编译并调试 hello`，`miDebuggerPath: /usr/bin/gdb`，`preLaunchTask: gcc: 编译 hello`。

## 主机共享目录（iot-workspace）

- 主机侧配置：VMware Workstation 17 虚拟机设置 → 选项 → 共享文件夹，启用的共享文件夹名为 `iot-workspace`，主机路径 `C:\Users\23103\Desktop\2026.12物联网实训`，读写均启用；`D:\开发环境\ubuntu-22.04\ubuntu-22.04.vmx` 中 `isolation.tools.hgfs.disable = "FALSE"`，`sharedFolder0.present/enabled/readAccess/writeAccess = "TRUE"`，`sharedFolder0.hostPath` 与 `sharedFolder0.guestName` 与上述一致。
- 虚拟机内访问：
  - `/mnt/hgfs/iot-workspace`：open-vm-tools 自动挂载（root 进程 `vmhgfs-fuse .host:/ /mnt/hgfs -o subtype=vmhgfs-fuse,allow_other`）；共享文件夹内容与主机工作区一致（含 `AGENTS.md`、`notes/`、`memory/`、`tools/` 等）。`/etc/fstab` 中 `.host:/ /mnt/hgfs/` 一行当前为注释状态。
  - `/home/gec/host-project`：同源挂载，内容与 `/mnt/hgfs/iot-workspace` 相同。持久化方式为用户级 systemd 服务 `/home/gec/.config/systemd/user/hgfs-workspace.service`（`active running`，`enabled`，挂到 `default.target.wants`）：`ExecStartPre=/bin/mkdir -p %h/host-project`、`ExecStart=/usr/bin/vmhgfs-fuse .host:/iot-workspace %h/host-project -f`、`ExecStop=/usr/bin/fusermount3 -u %h/host-project`、`Restart=on-failure`。旧服务 `host-project-mount.service` 仍在但为 `inactive dead`（被本服务取代的残留）。因 `gec` 的 `sudo` 需要密码（`sudo -n true` 返回“需要密码”），未改动 `/etc/fstab`；`Linger=no`，服务在 `gec` 登录（桌面或 SSH/VS Code）后由用户 systemd 启动。
- 直接编译：可在共享目录内直接 `gcc` 编译并运行，无需复制到虚拟机本地磁盘；临时测试目录已删除，主机工作区无残留。
- 注意：共享目录内文件经 VMware 共享层呈现为 `root` 属主、`rwxrwxrwx` 权限；在该目录编译/写入会直接落到主机工作区，不要在其中存放凭据或未脱敏数据。

## ARM 交叉编译工具链（2026-12-21）

- 用途：在 x86 虚拟机上把源码编译为可在 ARM Linux 开发板运行的程序；与开发板烧录是不同阶段（编译产出文件，烧录把文件写入板子存储）。
- 安装位置：`/usr/local/arm/5.4.0`（已存在于本机，属主 `gec`，2016 年时间戳）；`arm-linux-gcc` → `toolchain-wrapper` → `arm-none-linux-gnueabi-gcc.br_real`（GCC 5.4.0，Buildroot 2016.11）。
- 目标配置：`arm-none-linux-gnueabi`，`--with-cpu=cortex-a15`、`--with-float=soft`、`--with-abi=aapcs-linux`、`--with-mode=arm`、`--enable-languages=c,c++,fortran`、`--enable-threads` + `--enable-tls`（POSIX 线程模型）。软浮点表示不依赖硬件 FPU，兼容性优先、浮点性能较低。
- PATH：`~/.bashrc` 第 118 行 `export PATH=$PATH:/usr/local/arm/5.4.0/usr/bin`；当前会话 PATH 已含该目录。
- 运行时库：`cc1` 依赖 `libmpfr.so.4`；系统 `/usr/lib/x86_64-linux-gnu` 只有 `libmpfr.so.6`，直接用 `.so.6` 软链成 `.so.4` 存在 ABI 风险。改用工具链自带的正确版本 `/usr/local/arm/5.4.0/usr/lib/libmpfr.so.4`（4.1.5），通过 `/etc/ld.so.conf.d/arm-toolchain.conf` + `ldconfig` 加入系统库搜索路径，**未改动系统 `/usr/lib` 软链接**。
- 实测：`arm-linux-gcc -o hello_arm hello.c` 成功，`file hello_arm` → `ELF 32-bit LSB executable, ARM, EABI5 version 1 (SYSV), dynamically linked, interpreter /lib/ld-linux.so.3, for GNU/Linux 3.2.0, not stripped`；直接 `./hello_arm` 在 x86 上报"无法执行二进制文件"（符合预期，需在 ARM 板运行）。

## 验证记录（2026-12-21）

| 检查 | 命令/入口 | 实际结果 |
| --- | --- | --- |
| 虚拟机 IP | `vmrun getGuestIPAddress "D:\开发环境\ubuntu-22.04\ubuntu-22.04.vmx" -wait`；虚拟机 `ip -4 -br addr show scope global` | `192.168.253.128`；`ens33 UP 192.168.253.128/24` |
| 端口与 SSH | `Test-NetConnection 192.168.253.128 -Port 22`；`ssh ubuntu-vm` 执行 `hostname`、`whoami`、`gcc --version`、`systemctl is-active ssh` | `TcpTestSucceeded=True`；`gec-ubuntu`、`gec`、gcc 11.4.0（`Ubuntu 11.4.0-1ubuntu1~22.04.3`）、`active` |
| 密码备选认证 | `ssh -o BatchMode=yes -o PubkeyAuthentication=no -o PreferredAuthentications=password -o NumberOfPasswordPrompts=0 ubuntu-vm true` | `Permission denied (publickey,password).`（服务端同时提供公钥与密码认证方式） |
| 远程扩展 | 虚拟机内 `code-server --extensions-dir ~/.vscode-server/extensions --list-extensions --show-versions` | `ms-vscode.cpptools@1.35.6`、`ms-ceintl.vscode-language-pack-zh-hans@1.148.2026121910`；Windows 本机 `ms-vscode.cpptools` 不存在 |
| 编译运行（命令行，历史 gcc-demo） | `cd /home/gec/gcc-demo && gcc -g -Wall -Wextra -o hello hello.c && ./hello` | 退出码 0，输出 `Hello, World!` |
| VS Code 界面（历史 gcc-demo） | 远程窗口标题 `gcc-demo [SSH: ubuntu-vm] - Visual Studio Code`；状态栏左下角 `SSH: ubuntu-vm`；菜单 `终端 → 运行生成任务...` 执行默认任务 | 终端显示正在执行 `bash -c 'gcc -g -Wall -Wextra -o hello hello.c && ./hello'`，随后输出 `Hello, World!` |
| VS Code 调试器配置（历史 gcc-demo） | `.vscode/launch.json` JSON 校验；`/usr/bin/gdb` 存在（GNU gdb 12.1）；`gdb -batch -ex "break main" -ex "run" -ex "continue" ./hello` | 配置已写入、JSON 合法；gdb 在 `main` 命中断点后继续运行，输出 `Hello, World!` 并正常退出；图形界面 F5 调试未单独触发 |
| 共享目录配置 | 主机 `Select-String` 检查 `.vmx` 中 `sharedFolder`；虚拟机 `vmware-hgfsclient`、`mount \| grep hgfs`、`/etc/fstab` | `.vmx` 中共享文件夹启用、读写，主机路径 `C:\Users\23103\Desktop\2026.12物联网实训`，`guestName "iot-workspace"`；`vmware-hgfsclient` 输出 `iot-workspace`；`vmhgfs-fuse` 挂载于 `/mnt/hgfs`（root，自动）与 `/home/gec/host-project`（gec，同源） |
| 共享目录持久化 | 虚拟机 `systemctl --user is-enabled host-project-mount.service`；`systemctl --user restart host-project-mount.service`；`systemctl --user status` | `enabled`（`~/.config/systemd/user/default.target.wants/` 软链已创建）；单元文件已去除 CRLF 为 LF；重启服务后 `ExecStart` 退出码 0（当前挂载点已由手动进程挂载，`mountpoint -q` 为真故跳过挂载，服务转 `inactive (dead)` 属正常）；**未实际重启虚拟机验证** |
| 共享目录内 gcc 编译运行 | 分别在 `/mnt/hgfs/iot-workspace/_share_gcc_test`、`/home/gec/host-project/_share_gcc_test` 写入 `t.c`，执行 `gcc -Wall -Wextra -o t t.c && ./t`，随后 `rm -rf` 测试目录 | 两处均编译运行成功（输出 `shared gcc ok` / `host-project gcc ok`，退出码 0）；测试目录已删除，主机工作区无 `_share*` 残留 |
| ARM 交叉编译工具链 | `arm-linux-gcc -v`（末 3 行）；`ldd .../cc1 \| grep 'not found'`；`arm-linux-gcc -o hello_arm hello.c`；`file hello_arm`；`./hello_arm` | GCC 5.4.0 / Buildroot 2016.11 / 目标 `arm-none-linux-gnueabi`；修复前 `cc1` 缺 `libmpfr.so.4`，写入 `/etc/ld.so.conf.d/arm-toolchain.conf` 并 `ldconfig` 后依赖全满足；编译成功，`file` 显示 `ELF 32-bit LSB executable, ARM, EABI5 ...`；x86 直接执行报格式错误（符合预期） |

证据截图（本机临时目录）：
- `C:\Users\23103\AppData\Local\Temp\vscode-build-verified.png`：远程窗口、`SSH: ubuntu-vm` 与终端 `Hello, World!`
- `C:\Users\23103\AppData\Local\Temp\vscode-final-evidence2.png`：远程窗口打开 `hello.c`，C/C++ 扩展已加载，终端显示任务执行与 `Hello, World!`，状态栏显示 `SSH: ubuntu-vm`

## 已知限制与排障记录

- `apt-get` 锁被后台 `unattended-upgr` 持有时，等待锁释放后重试；不要手动删除锁文件。
- Remote-SSH 首次连接时虚拟机需下载并启动 VS Code Server，默认 12 秒连接超时曾导致失败；已把 `remote.SSH.connectTimeout` 设为 120 秒。
- 该版本 VS Code CLI 的 `code --remote ssh-remote+ubuntu-vm --install-extension ...` 实测把扩展装到了 Windows 本机而非远程；远程扩展需用虚拟机内 Server CLI（`.../server/bin/code-server --extensions-dir ~/.vscode-server/extensions --install-extension ms-vscode.cpptools --force`）安装，本机误装已卸载。
- 本机存在全局快捷键冲突时，`Ctrl+Shift+B` 可能被其他程序截获；可使用 VS Code 菜单 `终端 → 运行生成任务...`。
- 当前 IP 由 VMware NAT DHCP 分配；若虚拟机重启后地址变化，需同步更新 `C:\Users\23103\.ssh\config` 中 `Host ubuntu-vm` 的 `HostName`。
- `/home/gec/host-project` 依赖用户级服务 `hgfs-workspace.service`，`Linger=no` 意味着要在 `gec` 登录后才会自动挂载；重启后若尚未登录该目录为空，登录桌面或 SSH 后恢复（重启场景未实测）。最稳定的入口仍是开机即自动挂载的 `/mnt/hgfs/iot-workspace`。
- 虚拟机本地 `/home/gec/gcc-demo` 为共享目录挂载前的独立演示目录，现已无用途（待清理，本次未执行虚拟机操作）；当前示例工程与验证以工作区 `src/` 为准。
- 共享目录内文件由 VMware 共享层呈现为 `root` 属主、`rwxrwxrwx`；在其中编译会在主机工作区直接生成产物，需及时清理临时文件。
