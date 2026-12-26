# GEC6818 开发板触摸终端

面向 GEC6818 横屏的**智慧农业大棚**控制终端。开机先显示账号登录页，校验通过后进入主界面；800×480 屏幕从上到下分为 164 像素深绿信息区、两列设备卡片或六行状态表、56 像素底部导航。

- 登录页：左侧深绿品牌区与温室插画，右侧白色卡片含账号/密码输入框、登录按钮和 5 行单页软键盘（小写字母、数字、常用符号、退格、清空）。账号与密码哈希从板端 `.env` 的 `TERMINAL_USER`、`TERMINAL_PASS_HASH` 读取并用 SHA-256 校验；未配置、输入为空或账号密码错误时在按钮下方提示；登录成功后顶栏显示「退出登录」按钮。
- 大棚设备页：温室插画与环境读数（空气温度、空气湿度、光照强度）+ 四张设备卡片：补光灯（主题 `led002`）、报警蜂鸣器（`ring`）、彩光灯带（`rgb`，含 8 个预设色点）、通风电机（`motor008`）。
- 运行状态页：平台连接（云平台在线状态、服务地址、本次在线时长）+ 设备与数据表（空气温湿度、光照强度与四个设备的运行状态 / 读数、更新时间）。

设备通过巴法云 TCP（`tcp.bemfa.com:8344`）订阅、发布与心跳保活；界面直接写 Framebuffer 并用内嵌点阵字库、图标和插画绘制，无需 libjpeg 或外部图片，板端只需上传一个可执行文件与 `.env` 配置。

## 目录结构

```text
board-terminal/
├── Makefile              # arm-linux-gcc 交叉编译（make font 重生成字库）
├── README.md
├── tools/
│   └── gen_font.py       # 生成字库、图标和插画到 src/font_data.c/.h（Python + Pillow）
└── src/
    ├── main.c            # 登录页/双页界面、布局与点击命中、SHA-256 校验、UID/.env 读取
    ├── gfx.c/.h          # Framebuffer 映射、双缓冲、抗锯齿图形与文字绘制/垂直居中
    ├── touch.c/.h        # /dev/input/event0 坐标范围读取与点击识别
    ├── bemfa.c/.h        # 巴法云 TCP 订阅/心跳/发布/回执/重连与共享状态
    ├── font_data.c/.h    # 自动生成的字库与图形数据（勿手改）
```

## 配置与运行

- 私钥读取顺序：环境变量 `BEMFA_UID` → 当前目录 `.env` → `/tmp/.env`，文件内容为一行 `BEMFA_UID=<用户私钥>`；不要把真实私钥提交进仓库。
- 登录配置：在同一 `.env` 增加 `TERMINAL_USER=<账号>` 与 `TERMINAL_PASS_HASH=<64 位 SHA-256 十六进制>`（同样按环境变量 → 当前目录 `.env` → `/tmp/.env` 读取）。账号最长 31 个字符；密码哈希可用交互式输入生成，避免密码进入命令行历史与仓库：

  ```bash
  python3 -c "import hashlib,getpass; print(hashlib.sha256(getpass.getpass().encode()).hexdigest())"
  ```

  未配置或不合法时启动日志提示 `[login] 未配置 TERMINAL_USER / TERMINAL_PASS_HASH，登录功能不可用`，点击登录显示「未配置登录账号」；登录失败只记录 `[login] 登录失败`，不打印账号、密码或哈希。
- 可选环境变量：`BEMFA_HOST`、`BEMFA_PORT` 覆盖服务器地址（默认 `tcp.bemfa.com:8344`，用于本地模拟联调）；`TERMINAL_PAGE=info` 登录后直接进入运行状态页；`TERMINAL_TOUCH=<设备路径>` 覆盖触摸设备路径（用于虚拟触摸联调）。
- 程序日志与界面均不显示私钥、密码或哈希明文，界面不展示主题/协议细节（诊断信息留在运行日志）。

## 构建与部署

在已配置 `arm-linux-gcc` 的 Linux 环境中（如课程虚拟机）：

```bash
cd board-terminal
make
```

修改界面文案后先在装有 Pillow 9.1 或以上版本 的本机重新生成字库，再交叉编译：

```bash
python tools/gen_font.py     # 可选参数：指定中文字体文件；默认 msyh.ttc / simhei.ttf
make
```

部署到开发板（根分区空间极小，程序、配置与临时文件全部放 `/tmp`，重启后清空需重新上传）：

```bash
ssh <BOARD_USER>@<BOARD_IP> "mkdir -p /tmp/terminal"
scp -O build/app <BOARD_USER>@<BOARD_IP>:/tmp/terminal/app
scp -O /path/to/.env <BOARD_USER>@<BOARD_IP>:/tmp/.env
ssh <BOARD_USER>@<BOARD_IP>
cd /tmp/terminal && ./app
```

> 若本机 `scp` 走 SFTP 失败可加 `-O`；需要开发板能访问 `tcp.bemfa.com:8344`（直连外网或主机网络共享）。

### 持久化部署与开机自启（当前测试板）

- 当前测试板使用持久化分区 `/project`（`/dev/mmcblk0p7`，vfat，约 6.1 GB 可用）保存 `/project/terminal/app` 与 `/project/terminal/.env`；运行日志与临时文件仍放 `/tmp/terminal/`。开机进入 root shell 时 `/etc/profile` 挂载 `/project` 后执行防重复判断：若没有 `./app` 进程，则切到 `/project/terminal` 后台启动 `./app`。
- 原 `/etc/profile` 备份在 `/project/terminal/backups/profile.before-autostart`，修改版备份为 `profile.new`；追加片段经 `sh -n` 语法检查，文件从 1186 字节变为 1421 字节，仍占用原有 8×512 字节块，根分区可用余量保持 4 KB。不要向 `/` 写入额外文件或扩大该文件超过已分配空间；若需还原，用备份覆盖 `/etc/profile` 后 `sync` 重启。
- 效果：每次断电/重启后自动从 `/project/terminal` 启动终端，进程初始未登录，屏幕先显示登录页，不需要重新上传 `app` 与 `.env`。若运行中手动结束进程，不会自动拉起；重启或再次以登录 shell 触发 `/etc/profile` 时恢复。
- 离线备份与还原：工作区忽略目录 `references/backups/gec6818-terminal-20261226/` 与 VMware 家目录 `~/gec6818-terminal-backup-20261226/` 各一份，含自启版/历史 `/etc/profile` 备份、启动小文件、授权公钥、`app`、`.env`（不显示内容）、`restore-to-board.sh`、`README.md` 与 `MANIFEST.md5`。在 VMware 执行 `./restore-to-board.sh --check` 只读核对，执行 `./restore-to-board.sh` 还原 `/project/terminal/app`、`.env` 与 `/etc/profile`（先备份当前状态，校验空间/MD5/`sh -n`），随后 `sync; reboot`。

> 维护约定：教程第 10 章配套源码副本在 `notes/03-开发教程与进度/10-开发板触摸终端源码/`；改动 `Makefile`、`tools/gen_font.py` 或 `src/` 后需同步复制，保持两边一致（`font_data.c/.h` 与 `build/` 不复制）。

## 功能与协议

- 登录页：左侧 280 px 深绿品牌区（嫩芽图标、「智慧农业大棚 / 环境监控与设备管理」、欢迎文案与温室插画），右侧白色圆角卡片内含「账号」「密码」输入框（22 px 图标与提示文字，聚焦时绿色描边和闪烁光标）、主色登录按钮与 5 行 10 列单页软键盘。键值包含 `1`–`0`、`a`–`z`、`. - @ _ ! # $ % & * ( )` 与「退格」「清空」，密码以 `*` 遮蔽。点击输入框切换焦点，键盘输入写入当前焦点，长度上限 31 字符。点击登录校验 `TERMINAL_USER` 与 `TERMINAL_PASS_HASH`（SHA-256，大小写不敏感），成功后清空输入并进入大棚设备页，底部提示「登录成功」；失败分别提示「请输入账号和密码」「账号或密码错误」「未配置登录账号」。登录后顶栏显示 32 px 高「退出登录」按钮，点击清空输入并回到登录页，网络线程保持运行。
- 主界面两页顶部用嫩芽图标和「智慧农业大棚」标识左对齐，右侧圆点配文字表示云平台在线、连接中或离线。导航从 y=424 开始，左右各占半屏，当前页有绿色图标和顶部短线。
- 大棚设备页：
  - 棚内环境：`dht004` 的 `on#温度#湿度` 与 `lux006` 的 `on#<照度>`，分别显示为空气温度（℃）、空气湿度（%）、光照强度（lux），超过 60 秒无更新显示 `--`。 常规读数用 42 px 数字，超宽时切为 22 px。
  - 设备卡片：左侧灯泡、铃铛、灯带或风扇图标+ 设备名 + 运行状态 + 右侧 70×38 开关；彩光灯带卡片下方附 8 个预设色点（红橙黄绿青蓝紫白，与 `miniprogram/config.js` 一致）。状态文案：待机 / 已开启 / 报警中 / 已点亮 / 运行中 / 已关闭 / 指令已发送 / 未响应。
  - 触摸：启动时用 `EVIOCGABS` 读取 `ABS_X`/`ABS_Y` 实际范围（本板 ft5x0x 为 `0..800`、`0..480`）并线性映射到 800×480，`BTN_TOUCH` 抬起判定点击；不要写死 `*800/1024`、`*480/600`，否则落点整体缩小会误命中其他卡片。
  - 整卡点击切换开关，彩光灯带上半区切换开关，下方色带分为 8 个选色区，点在色点之间也只选色。每个色点的触控范围至少为 44×48，发送 6 位十六进制颜色。等待回执时开关变为琥珀色，同一设备不重复发送。12 秒内未收到同主题 `ack#<指令>` 回执显示「未响应」。离线点击在底部提示「未连接，无法控制」。
  - 非 `ack#` 的控制主题消息（其他控制端指令或巴法云对己方发布的回显）不改设备确认状态。
- 运行状态页：
  - 顶部显示本次在线时长和服务地址，断开后时长显示 `--`，重连后重新计时。
  - 表格每行 32 px，按设备与数据、状态或读数、上次更新三列排布。传感器曾有数据但超过 60 秒未更新时显示「数据已过期」。
- TCP 协议沿用原 `src/tcp_client.c`：连接后发送 `cmd=1&uid=...&topic=led002,dht004,ring,rgb,lux006,motor008` 订阅，每 60 秒 `ping` 心跳，断线 3 秒后重连；消息与发布均按行（`\r\n`）收发。
- 状态共享用互斥锁保护，网络线程与界面线程分离；界面只在状态变化或每秒刷新时重绘并整帧拷贝到 `/dev/fb0`。

## 已知边界

- 登录软键盘为单页简化布局：仅小写字母、数字与 `. - @ _ ! # $ % & * ( )`，不含大写切换、中文或分页符号；账号与密码各最长 31 个字符。登录配置与私钥同在 `.env`，开发板重启后 `/tmp` 清空需重新上传；没有修改密码或找回密码界面，调整账号密码需更新 `.env` 后重启程序；配置只在启动时读取一次。未配置合法哈希时不提供默认账号，也不会绕过登录。
- `led002`（界面显示“补光灯”）目前没有真实设备接入实验箱网关，控制后不会收到回执，界面会按约定显示「未响应」。
- 界面按大棚使用者优化，不含小程序中的智能联动、场景、记录与告警、设备改名、云端定时与深色主题开关；设备显示名与硬件/主题对应关系：补光灯=`led002`、报警蜂鸣器=`ring`、彩光灯带=`rgb`、通风电机=`motor008`。设备在线判断仅依据 TCP 连接与消息时效。
- 开发板根分区仅剩约 4 KB，不能写入 `/` 或 `/lib`；本程序不依赖 `libjpeg.so`，无需上传动态库。

## 验证记录

- 2026-12-26 交叉编译通过（`arm-linux-gcc`，零警告），产物为 32 位 ARM ELF。
- 板端实机（Framebuffer 截图核对）：设备页、设备信息页布局与中文显示正常；接入本地模拟巴法云 TCP 服务完成点击注入联调：底部导航切换、整张卡片点击控制（`ring on` 回执 `ack#on`、`rgb 0000ff` 回执 `ack#0000ff`、`led002 on` 无回执 12 秒后变为「未确认」）、未连接点击提示「未连接，无法控制」、设备信息页主题最新消息与相对时间更新，均在帧缓冲截图与应用日志中核对通过。
- 2026-12-26 真实巴法云端到端联调通过（开发板经主机 WLAN→以太网共享直连 `tcp.bemfa.com:8344`）：实时显示实验箱 `dht004`（`on#25.x#44.x`）与 `lux006`（`on#518` 等）；点击卡片控制 `ring on/off`、`rgb 0000ff/off`、`motor008 on/off` 均收到同主题 `ack#` 回执并更新状态，`led002 on` 仅回显无回执，12 秒后显示「未响应」；运行状态页显示平台连接、设备与数据读数及相对时间。帧缓冲截图与日志见内部证据 `references/board-terminal/fb_real_*.png`。
- 触摸坐标范围修复（2026-12-26 反馈“点直流电机却蜂鸣器响”）：读取 `/dev/input/event0` 的 `ABS_X/Y` 范围实为 `0..800` / `0..480`，原固定 `*800/1024`、`*480/600` 把落点缩小约 20%，点右下“直流电机”落到右上“蜂鸣器”卡片；改为 `EVIOCGABS` 动态映射后重新上传，启动日志 `[touch] 范围 X=0..800 Y=0..480 -> 800x480`，实机触摸点击 `(725,304)`/`(719,333)` 正确发布 `motor008 on`/`off` 并收到 `ack#on`/`ack#off`。虚拟触摸（自建设备范围 1024×600）同样按实际范围映射。
- 断线重连：本地模拟服务停止/恢复时，日志出现「连接断开，3 秒后重连」「连接失败，3 秒后重试」与自动重新订阅成功。
- 智慧农业大棚 UI 优化（2026-12-26）：按大棚使用者重建两页界面与文案，绿色主题、圆形功能图标、状态胶囊、设备与数据表；真实云平台下用虚拟触摸注入完成四种状态（指令已发送 / 报警中 / 已点亮 / 运行中 / 未响应）与运行状态页联调，帧缓冲截图 `references/board-terminal/fb_ui_device.png`、`fb_ui_status.png`、`fb_ui_timeout.png` 核对无重叠、截断或缺字。
- 800×480 界面重构（2026-12-26）：重新生成 16/22 px 字库、42 px 数字、图标和温室插画，ARM 编译无警告。开发板实机核对双页、在线状态和实时温湿度、光照，截图见 `references/board-terminal/green_board_devices.png` 和 `green_board_status.png`。四卡开关、八色选择、导航、离线提示和等待时防重复点击使用本地模拟验证。部署后从板端日志观察到点击事件以及蜂鸣器、灯带、电机回执。本轮未主动注入实机点击或操作真实设备，未逐项核对手指落点与执行器动作。
- 登录界面（2026-12-26，本地模拟验证并已部署登录页）：`references/board-terminal/green_preview.c` 增加 SHA-256 测试向量（`abc`、`password` 与 100 字节多块输入）、环境变量配置读取、软键盘输入/退格/清空、焦点切换、空值/错误/未配置提示、登录成功与退出登录断言并全部通过；ARM 交叉编译零警告，产物为 32 位 ARM ELF（MD5 `b7f67380b0a42df63daacea549333dec`）。预览截图 `references/board-terminal/login_empty.png`、`login_filled.png`、`login_error.png`、`login_success.png`，原双页模拟断言同步通过。随后将本地 `src/.env` 的密码哈希补齐，上传到板端 `/tmp/.env`（仅核验键值与长度，不记录内容），停止旧进程并重启终端；实机日志无“未配置”，帧缓冲截图 `references/board-terminal/login_ready.png` 与本地登录页一致。账号密码触摸输入、登录跳转与退出登录尚未实机操作验收。
- 登录页文字居中修正（2026-12-26）：像素测量原输入框占位文字/输入值偏下约 4–6 px、退出登录约 3–4 px、登录按钮与键盘标签也偏低；`gfx.c/.h` 新增 `gfx_text_vcenter()`/`gfx_text_centered()` 按字形位图实际上下边界居中，登录页输入框、登录按钮、软键盘标签与顶栏退出登录统一使用。本地模拟断言通过，预览 `login_empty.png`/`login_filled.png`/`green_devices.png` 与实机登录页截图 `references/board-terminal/login_centered.png` 核对居中（占位文字上下边距 10/11 px、输入内容 12/12 px、登录按钮 11/11 px、退出登录 8/9 px、键盘标签 9/10 px）。ARM 交叉编译零警告（MD5 `c45334af21880af921138cda1d8fec3e`），已备份旧程序并重传重启；退出登录实机点击仍待手指验收。
- 持久化与开机自启（2026-12-26）：将 `app`（MD5 `c45334af21880af921138cda1d8fec3e`）与含登录配置的 `.env` 放到 `/project/terminal/`，备份 `/etc/profile` 到 `/project/terminal/backups/profile.before-autostart` 后在挂载 `/project` 末尾追加防重复自启片段；`sh -n` 通过，大小 1421 字节、保持 8 个 512 字节块，根分区余量仍 4 KB。连续两次 `sync; reboot` 验证：开机后自动出现终端进程（PID 170/169，`exe=/project/terminal/app`、`cwd=/project/terminal`），启动日志含触摸范围与 bemfa 启动且无「未配置」，帧缓冲截图 `references/board-terminal/boot_login_1.png`、`boot_login_2.png` 均为登录页；未操作触摸与真实设备。
- 离线备份与还原验证（2026-12-26）：备份 `references/backups/gec6818-terminal-20261226/` 与 VM `~/gec6818-terminal-backup-20261226/`，14 项 `MANIFEST.md5` 校验通过；`restore-to-board.sh --check` 输出 `CHECK_OK`；实际执行还原脚本后旧状态备份到 `/project/terminal/backups/pre-restore-20261226-211111`，暂存 MD5 校验、原位写回自启版 `/etc/profile`（1421 字节 ≤ 已分配 4096 字节）与 `sh -n` 通过；重启后自动进入登录页（`exe=/project/terminal/app`、`cwd=/project/terminal`，日志无「未配置」、`.env` 三项格式正常），实机截图 `references/board-terminal/restore_test_login.png`。
