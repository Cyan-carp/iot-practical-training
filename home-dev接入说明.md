# home-dev 接入说明（跳板与开发虚拟机）

> 验证时间：2026-12-21（北京时间）。连接、只读盘点与 VM119 创建/验证命令在本人电脑的 Git Bash / OpenSSH 客户端实测通过。本文用途是**在 PVE 宿主上使用开发专用虚拟机**，不是操作现有 PowerSystem 生产虚拟机。开发虚拟机 **VM119 `ubuntu-dev`**（Ubuntu 22.04.5 LTS，`192.168.111.120`）已按所有者要求于 2026-12-21 创建并运行。

## 一、用途与红线

- **目标**：经 `home-dev` 跳板登录 PVE 宿主 `192.168.111.3`，在 PVE 上使用开发专用虚拟机，后续开发都在新虚拟机内进行。
- **当前开发虚拟机**：VM119 `ubuntu-dev`（PVE 节点 `DL380G9`，Ubuntu 22.04.5 LTS，`192.168.111.120`，4 vCPU / 8GB / 40GB，已运行）。
- **严禁触碰的生产资源**：现有虚拟机 **VM117**（PVE 名称 `cyan-carp`，主机名 `powersystem-prod`，`192.168.111.103`，当前运行中）属于 PowerSystem 生产环境。不得对 117 执行 `qm start/stop/reboot/shutdown/set/config/destroy/resize/migrate`、`qm guest exec` 写操作、快照或磁盘/网络修改；不得修改其配置、数据、容器或业务入口。
- 新开发虚拟机必须使用**新的 VMID**（不得复用 117）、独立磁盘与独立主机名/IP；不要照搬或覆盖 VM117 的文件和目录。
- 除只读探测外，新建/删除虚拟机、分区、安装系统、改网络等写入动作需所有者当次明确授权后执行。

## 二、通道概览

```text
本人电脑（当前网段 10.141.228.60，无法直达 192.168.111.x）
  │
  ├─ ssh -J home-dev ──► home-dev（DESKTOP-LHHD9GR，在 192.168.111.x 局域网）
  │                         │
  │                         ├─► PVE 宿主 192.168.111.3（主机名 DL380G9）── 直接 root SSH
  │                         │        ├─ 现有 VM117 cyan-carp / powersystem-prod（生产，禁止操作）
  │                         │        └─ 开发虚拟机 VM119 ubuntu-dev（192.168.111.120，已创建）
  │                         │
  │                         └─► 开发虚拟机 192.168.111.120:22 ── 使用本机 id_ed25519 密钥登录
  │
  └─ 生产业务访问：https://www.cyancarp.cn/ （PowerSystem 生产入口，本工作区不用于开发）
```

关键点：`home-dev` 只做 TCP 转发，**不需要**在它上面放两台服务器的私钥；登录目标服务器使用的是**本人电脑** `~/.ssh/id_ed25519` 这把密钥（其公钥已登记在 PVE 的 `root` 账户下，也已通过 cloud-init 注入开发虚拟机 `ubuntu` 用户）。

## 三、前置条件（已具备）

- 本人电脑 `C:\Users\23103\.ssh\config` 中已有 `Host home-dev` 别名（指向 `8.138.42.212:6002`，用户 `admin`，使用 `frp_remote_ed25519` 密钥）。
- 本人电脑 `C:\Users\23103\.ssh\id_ed25519` 已被 PVE（`192.168.111.3`）授权。
- `home-dev` 与 `192.168.111.3`、`192.168.111.103`、`192.168.111.120` 在同一局域网。
- `home-dev` 自身 `C:\Users\admin\.ssh` 只有 `id_ed25519`（主云用）和 `frp_remote_ed25519`（FRP 自用），没有内网服务器的登录密钥，这是正常的。

## 四、连接 PVE 宿主与开发虚拟机

PVE 宿主交互式 shell：

```bash
ssh -J home-dev root@192.168.111.3
```

单条远程命令（脚本/自动化用法）：

```bash
ssh -o BatchMode=yes -o ConnectTimeout=8 -J home-dev root@192.168.111.3 "hostname; uptime"
```

登录开发虚拟机 VM119（使用本机 `~/.ssh/id_ed25519`，用户 `ubuntu`，sudo 免密）：

```bash
ssh -J home-dev ubuntu@192.168.111.120
```

单条远程命令：

```bash
ssh -o BatchMode=yes -o ConnectTimeout=8 -J home-dev ubuntu@192.168.111.120 "hostname; . /etc/os-release; echo \$PRETTY_NAME"
```

预期输出 `ubuntu-dev` 与 `Ubuntu 22.04.5 LTS`。

## 五、PVE 只读盘点（2026-12-21 实测）

```bash
ssh -o BatchMode=yes -o ConnectTimeout=10 -J home-dev root@192.168.111.3 "hostname; pveversion; qm list; pvesm status; pvesh get /cluster/resources --type vm --output-format json"
```

实测结果：

| 项 | 结果 |
| --- | --- |
| PVE 版本 | `pve-manager/8.2.4/faa83925c9641325`（内核 `6.8.12-1-pve`） |
| 集群节点 | 双节点集群：`R730XD`（nodeid 1）与 `DL380G9`（nodeid 2，`192.168.111.3`） |
| DL380G9 本机虚拟机 | VM117 `cyan-carp`（`running`，16384 MB，64.00 GB，**生产禁止操作**）；VM119 `ubuntu-dev`（`running`，8192 MB，40 GB，开发用） |
| 全局 VMID 占用 | 101–118 已用（其中 118 为 R730XD 上的 `tuggle-core`）；新建开发虚拟机选用全局空闲的 119 |
| 存储 | `local`（dir，active，总量约 400.9 GB）；`local-zfs`（zfspool，active，总量约 460.4 GB）；`HDD`、`oj-seed` 为 disabled |
| 开发虚拟机 | VM119 已创建并运行；4 vCPU / 8192 MB / 40 GB（`local-zfs`）；详见第六节 |

## 六、开发虚拟机 VM119（已创建并运行，2026-12-21）

| 项 | 值 |
| --- | --- |
| VMID / 名称 | `119` / `ubuntu-dev`（节点 `DL380G9`） |
| 系统 | Ubuntu 22.04.5 LTS（`jammy-server-cloudimg-amd64.img`，内核 `5.15.0-208-generic`） |
| 规格 | 4 vCPU / 8192 MB / 40 GB（`local-zfs`，`scsi0`） |
| 网络 | `vmbr0`，静态 `192.168.111.120/24`，网关 `192.168.111.1`，DNS `223.5.5.5`，MAC `BC:24:11:FD:D0:44` |
| 登录 | `ssh -J home-dev ubuntu@192.168.111.120`（用户 `ubuntu`，sudo 免密，已注入本机 `~/.ssh/id_ed25519` 公钥） |
| 状态 | `running`；cloud-init 完成；`qemu-guest-agent` 已安装并 active；Ubuntu 默认 GNOME 图形桌面 + xrdp 已配置（见下） |

创建要点（仅操作 119，不涉及 117）：

1. 先用 `pvesh get /cluster/resources --type vm --output-format json` 查集群全局 VMID（`qm list` 只显示本机节点；118 已被 R730XD 的 `tuggle-core` 占用）。
2. 下载并校验镜像到 `/var/lib/vz/template/iso/jammy-server-cloudimg-amd64.img`（SHA256 与官方 `SHA256SUMS` 一致）。
3. `qm create 119 --name ubuntu-dev --memory 8192 --cores 4 --cpu host --scsihw virtio-scsi-pci --net0 virtio,bridge=vmbr0 --agent enabled=1 --ide2 local-zfs:cloudinit --ciuser ubuntu --sshkeys <公钥文件> --ipconfig0 ip=192.168.111.120/24,gw=192.168.111.1 --nameserver 223.5.5.5`。
4. `qm importdisk 119 /var/lib/vz/template/iso/jammy-server-cloudimg-amd64.img local-zfs --format raw`。
5. `qm set 119 --scsi0 local-zfs:vm-119-disk-0,discard=on,ssd=1 --boot order=scsi0`；`qm resize 119 scsi0 40G`；`qm start 119`。

### 图形桌面与远程连接（2026-12-21 配置）

- 桌面环境：Ubuntu 默认 GNOME 桌面（`ubuntu-desktop-minimal`、`gnome-shell 42.9`、`ubuntu-session`、`yaru-theme-*`、`ubuntu-wallpapers`、Ubuntu Dock、`gnome-terminal`、`nautilus` 等），中文语言包 `language-pack-zh-hans`、`language-pack-gnome-zh-hans`，中文字体 `fonts-noto-cjk`；系统 locale 为 `zh_CN.UTF-8`（`/etc/default/locale`）。原 XFCE 仍保留为备用。
- 远程桌面：`xrdp` 0.9.17 + `xorgxrdp` + `xserver-xorg-core`，已启用并监听 3389；已屏蔽 `colord.service` 避免登录时弹出“色彩管理设备”认证框。
- 会话配置：`/home/ubuntu/.xsession` 启动 `gnome-session --session=ubuntu`（`GNOME_SHELL_SESSION_MODE=ubuntu`、`XDG_CURRENT_DESKTOP=ubuntu:GNOME`、`LIBGL_ALWAYS_SOFTWARE=1`，并清理 `DBUS_SESSION_BUS_ADDRESS`/`XDG_RUNTIME_DIR`）。
- `ubuntu` 账号当前没有密码（SSH 使用密钥登录）；首次 RDP 登录前需在本机终端执行 `ssh ubuntu-dev`，再执行 `sudo passwd ubuntu` 设置密码。
- 本机 Windows 上建立 SSH 隧道：`ssh -N -L 13389:127.0.0.1:3389 ubuntu-dev`（保持窗口打开）。
- 打开 Windows“远程桌面连接”（`mstsc`），计算机填 `127.0.0.1:13389`，用户名 `ubuntu` 与刚设置的密码；会话选择 `Xorg`，进入 Ubuntu GNOME 桌面后即可用 Windows 截图工具截图。登录时若出现“屏幕锁定已禁用”提示为 xrdp 环境提示，不影响使用。
- 一键启动：原桌面快捷方式 `Ubuntu开发机远程桌面.lnk` 已按所有者 2026-12-21 要求删除（改用本机 VMware 虚拟机）；脚本 `tools/launch-ubuntu-rdp.ps1` 保留，可手动运行以建立 `13389→3389` 的 SSH 隧道并打开 `mstsc`（`127.0.0.1:13389`，窗口 1366×768），关闭远程桌面窗口后自动结束隧道；首次连接输入 `ubuntu` 密码时可勾选“记住我”。
- 已用临时账号端到端验证并截图确认 GNOME 中文桌面正常（`gnome-shell` 等进程运行、画面为 Ubuntu 默认桌面）；测试账号与临时客户端已删除；未将任何密码写入文档或记忆。

## 七、PowerSystem 生产虚拟机 VM117（只读了解，禁止操作）

- VM117（`cyan-carp` / `powersystem-prod`，`192.168.111.103`）承载 PowerSystem 生产环境；其 22 端口不能直连（`Permission denied (publickey)`），历史核验只用于确认生产身份，不用于本工作区开发。
- 禁止把 VM117 当作开发机、测试机、构建机或发布目标；不要复用其目录、磁盘、数据库、容器和端口。
- 任何涉及新建、启动、停止、重启、删除虚拟机或修改网络/存储的写入动作，都须先取得所有者当次明确授权；不得对 117 执行。

## 八、建议的 SSH 别名（可选）

在本人电脑 `C:\Users\23103\.ssh\config` 末尾追加，后续可直接 `ssh pve` 与 `ssh ubuntu-dev`：

```text
Host pve
    HostName 192.168.111.3
    User root
    ProxyJump home-dev

Host ubuntu-dev
    HostName 192.168.111.120
    User ubuntu
    ProxyJump home-dev
```

不要给 `192.168.111.103` 设别名后直连，它是生产机。

## 九、不可用路径与注意事项

- **不要再用 `root@8.138.10.222 -p 7070`**：当前本机连接超时。
- **不要接受 `8.138.10.222:22` 的 SSH 主机密钥**：该地址返回主机密钥变更告警，与已登记密钥不一致，身份待确认。
- **`home-dev` 直连 PVE/VM117 均失败**：不要试图在 home-dev 上放密钥，跳板方式已够用。
- **凭据与密钥**：本说明不保存任何密码、私钥或令牌内容；不要把私钥复制到聊天、文档或服务器。
- **操作边界**：以上通道默认可用于只读检查；新建/启动/停止/删除虚拟机、修改网络或存储等写入动作须当次明确授权；无论何种情况都不操作 VM117 与 PowerSystem 生产环境。
- **集群 VMID 校验**：不要在 DL380G9 上只看 `qm list` 就认定 VMID 空闲；必须用 `pvesh get /cluster/resources --type vm` 查全局占用。

## 十、2026-12-21 实测记录

| 检查项 | 结果 |
| --- | --- |
| `ssh -J home-dev root@192.168.111.3 "hostname; uptime"` | 成功，返回 `DL380G9` |
| `ssh -J home-dev root@192.168.111.103 hostname`（直连 VM117） | 失败：`Permission denied (publickey)`（生产机，不用于开发） |
| `qm list`（DL380G9） | VM117 `cyan-carp` running（16384 MB，64 GB）；VM119 `ubuntu-dev` running（8192 MB，40 GB） |
| `pvesh get /cluster/resources --type vm`（只读） | 集群节点 `R730XD`、`DL380G9`；VMID 101–118 已用（118 为 R730XD 的 `tuggle-core`），选择全局空闲 119 |
| 创建开发虚拟机（仅 VMID 119） | `ubuntu-dev` 创建并启动，`local-zfs` 导入 Ubuntu 22.04 云镜像并扩至 40G；`qm status 119` 为 `running` |
| `ssh -J home-dev ubuntu@192.168.111.120` | 成功；`Ubuntu 22.04.5 LTS`、4 核、7.8GiB 内存、39G 根分区、IP `192.168.111.120/24`、cloud-init 完成、sudo 免密、外网 HTTP 200、`qemu-guest-agent` active |
| VM117 状态复核（只读） | 仍为 `running`，未做任何写操作 |
| 公网业务入口 `https://www.cyancarp.cn/` | HTTP 200，`/api/v1/ping` 返回 `code=0`、遥测 `running/ready`（PowerSystem 生产入口，本工作区不用于开发） |
