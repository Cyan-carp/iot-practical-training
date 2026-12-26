---
status: 草稿
scope: 第八章：实验箱 ZigBee 节点（蜂鸣器/RGB）经协调器网关接入云平台
updated: 2026-12-26
---

# 08 实验箱 ZigBee 节点接入云平台（蜂鸣器/RGB）

本章以综合实验箱的节点 04（蜂鸣器/RGB 灯）、节点 05（ZigBee 协调器）和节点 11（含 WiFi 模块）为例，把原本只在 ZigBee 局域网内工作的 Modbus 执行器接入云平台：协调器在 Z-Stack 工程中把云平台文本协议转换成 Modbus 写寄存器帧，经 ZigBee 广播给节点 04；执行后向主题发布 `ack#` 回执，供控制端确认状态。同一网关还可扩展其他 ZigBee 终端（温湿度、光敏、直流电机等，见第 9 步）。平台地址、私钥与主题名均为占位示例，按实际值替换。

## 学习目标

- 理清 ZigBee 节点 04 的硬件链路：STC 单片机 + CC2530（ZigBee 终端）+ 蜂鸣器/RGB 灯，串口 9600-8-N-1、Modbus 地址 `0x04`。
- 用 CC Debugger + SmartRF Flash Programmer 烧写 CC2530 固件，用 STC-ISP 烧写 STC 固件并配置 Modbus 地址。
- 在协调器工程（Z-Stack 2.5.0 `GenericAppV2.3`）中实现：云平台订阅与心跳、`cmd=2` 指令解析、Modbus 帧构造与队列发送、`ack#` 回执。
- 用 WiFi 模块把协调器串口接入云平台，并在控制端通过两个主题完成控制与状态确认。
- 掌握 PANID、S1 三档开关与多节点协同的排障方法。
- 能用同一网关扩展其他终端：07 温湿度（周期读 `0x0014` 发布 `on#温度#湿度`）、06 光敏（周期读 `0x002A` 发布 `on#照度`）、08 直流电机（订阅控制主题，写 `0x0048` 启动/停止并回执 `ack#`）。

## 前置条件

- 已完成 [07-物联网云平台TCP接入与多线程保活](07-物联网云平台TCP接入与多线程保活.md)，理解 `cmd=1` 订阅、`cmd=2` 发布、`ping` 心跳与 `ack` 确认机制。
- 硬件：综合实验箱（节点 04、05、11 可用；06/07/08 可选）、CC Debugger 烧录器、USB-RS232 串口线、公公交叉 RS232 数据线、2.4 GHz 手机热点。
- 软件：IAR EW8051（8.10 或 10.10，需有效授权）、Z-Stack 2.5.0 出厂源码包、SmartRF Flash Programmer（1.9.0 及以上）、STC-ISP、Keil C51（仅当需改 STC 源码时使用）、HLK-RM04 串口配置工具。
- 已在云平台控制台创建两个 TCP 主题：`<BUZZER_TOPIC>`（蜂鸣器，示例 `ring`）与 `<RGB_TOPIC>`（RGB 灯，示例 `rgb`），并取得 `<CLOUD_UID>`。

## 操作步骤

1. 约定占位符：

   | 占位符 | 含义 | 示例/说明 |
   | --- | --- | --- |
   | `<CLOUD_HOST>` / `<CLOUD_PORT>` | 云平台 TCP 地址与端口 | 见平台控制台 |
   | `<CLOUD_UID>` | 用户私钥 | 只写入本地配置，不写入源码与文档 |
   | `<BUZZER_TOPIC>` / `<RGB_TOPIC>` | 蜂鸣器、RGB 主题 | 小写字母数字，按控制台实际填写 |
   | `<PANID>` | ZigBee 网络 ID | 协调器与终端必须一致，见实验箱套号表 |
   | `<WIFI_SSID>` / `<WIFI_PASSWORD>` | 2.4 GHz 热点 | WiFi 模块 STA 连接用 |

2. 硬件拓扑与 S1 三档开关：

   ```text
   [节点04 蜂鸣器/RGB] ⇢ ZigBee ⇢ [节点05 协调器 CC2530]
                                        │ S1 右（DB9↔CC2530）
                                        │ 公公交叉 RS232 线
                                 [节点11 WiFi 模块] ── S1 右（DB9↔WiFi 模块）
                                        │ Wi-Fi STA → <WIFI_SSID>
                                        ↓ TCP 客户端
                              <CLOUD_HOST>:<CLOUD_PORT>
   ```

   S1 三档定义：左 = STC↔DB9（烧录/串口调试）；中 = STC↔射频模块（正常运行）；右 = 射频模块↔DB9（配 WiFi、接串口）。节点 04 运行拨中间；节点 05 与节点 11 拨右。节点 11 的 STC（温湿度）此时不参与，该节点不再上报温湿度数据。

3. 烧写节点 04：

   - CC2530：用 CC Debugger（灯绿色，否则按复位键）和 SmartRF Flash Programmer 烧入与 `<PANID>` 对应的终端固件（`EndDevice...蜂鸣器RGB灯-04.hex`）。
   - STC：S1 拨左、USB-RS232 接电脑，STC-ISP 选芯片 `STC12C5A16S2` 与对应 COM 口，烧入 `Sub_Modbus.hex`（重新上电下载）。用串口调试助手 9600-8-N-1、十六进制发送 `FF 30 00 04 00 01`，返回 `04 30 00 04 00 01` 即地址配置成功。
   - 烧完断电，S1 拨回中间。

4. 节点 04 的 Modbus 控制帧（功能码 `0x10`，起始地址 `0x005A`，写 2 个寄存器共 4 字节数据，CRC16 低字节在前）：

   | 动作 | 完整帧（十六进制） |
   | --- | --- |
   | 全关 | `04 10 00 5A 00 02 04 00 00 00 00 67 20` |
   | 全开 | `04 10 00 5A 00 02 04 05 00 00 00 67 EC` |
   | 开蜂鸣器 | `04 10 00 5A 00 02 04 01 01 00 00 37 1C` |
   | 关蜂鸣器 | `04 10 00 5A 00 02 04 01 00 01 00 67 4C` |
   | 开红灯 | `04 10 00 5A 00 02 04 02 01 00 00 37 58` |
   | 关红灯 | `04 10 00 5A 00 02 04 02 00 01 00 67 08` |
   | 开绿灯 | `04 10 00 5A 00 02 04 03 01 00 00 36 A4` |
   | 关绿灯 | `04 10 00 5A 00 02 04 03 00 01 00 66 F4` |
   | 开蓝灯 | `04 10 00 5A 00 02 04 04 01 00 00 37 D0` |
   | 关蓝灯 | `04 10 00 5A 00 02 04 04 00 01 00 67 80` |

   CRC16：初值 `0xFFFF`、多项式 `0xA001`，对前 11 字节计算，结果低字节先发。4 字节数据字段的语义以原厂资料为准，可简化为“第 1 字节为通道（1 蜂鸣器、2 红、3 绿、4 蓝），第 2 字节开、第 3 字节关”；RGB 无亮度调节时按每路开关处理（非 0 即开）。

5. 修改协调器固件（Z-Stack 2.5.0 `Projects/zstack/Samples/GenericAppV2.3`）：

   新建 `Source/cloud_config.h`（与 `GenericApp.c` 同目录），只放占位配置：

   ```c
   #ifndef CLOUD_CONFIG_H
   #define CLOUD_CONFIG_H
   #define CLOUD_UID        "<CLOUD_UID>"
   #define CLOUD_SUB_TOPICS "<BUZZER_TOPIC>,<RGB_TOPIC>"
   #endif
   ```

   原工程串口为透明桥：串口收到的字节直接通过 `AF_DataRequest` 发给终端，终端回来的数据原样回写串口。改造为云平台网关要点：

   - `GenericApp_Init` 中 `HalUARTOpen(0, &uartConfig)` 之后发送一次订阅并启动 5 秒周期事件：
     `cmd=1&uid=<CLOUD_UID>&topic=<BUZZER_TOPIC>,<RGB_TOPIC>\r\n`。
   - 周期事件（每 5 秒）：未收到 `cmd=1&res=1` 时重发订阅；之后每 60 秒重发订阅并穿插 `ping\r\n` 心跳。
   - UART 接收回调只把字节写入 512 字节以内的环形缓冲并 `osal_set_event`；在 OSAL 事件里按 `\n` 切行解析：
     - `cmd=1&...` → 标记已订阅；
     - `cmd=2&...&topic=<RGB_TOPIC>&msg=...`（或 `<BUZZER_TOPIC>`）→ 提取 `topic`、`msg`；忽略 `msg=ack#...` 的自身回显与 `res=1` 应答。
   - 指令映射与队列：
     - 蜂鸣器 `on` → 通道 1 开帧；`off` → 通道 1 关帧；
     - RGB `off` 或 `000000` → 全关帧；`on` → 红/绿/蓝三路开帧；6 位十六进制颜色 → 三路分别按“分量非 0 则开、为 0 则关”生成 3 帧（如 `ff0000` → 红开、绿关、蓝关）；
     - 帧结构 `04 10 00 5A 00 02 04 d0 d1 d2 d3 crcL crcH`，在协调器里用 CRC 函数现算末两字节；
     - 队列最多 4 帧，发送一帧后延时 300 ms 再发下一帧（OSAL 定时事件），避免广播过快导致终端串口拥塞；
     - 全部帧发出后向对应主题发布 `cmd=2&uid=<CLOUD_UID>&topic=<TOPIC>&msg=ack#<原指令>\r\n`。
   - 终端经 ZigBee 返回的 Modbus 应答不再回写串口（否则会把二进制帧灌给云平台），只在 `GenericApp_MessageMSGCB` 中闪烁指示灯。
   - `f8wConfig.cfg` 的 `ZDAPP_CONFIG_PAN_ID` 改为与终端固件一致的 `<PANID>`（如 `0x26A1`）。
   - 内存与工具链适配：新增缓冲控制在 XDATA 余量内（环形缓冲 ≤160、行缓冲 ≤110、发送缓冲 ≤100 字节）；IAR 10 编译旧 Z-Stack 工程时若报 `?V1`…`?V15` 未定义，是启动文件虚拟寄存器定义缺失，在 `chipcon_cstartup.s51` 的 `VIRTUAL_REGISTERS` 段补充 `?V0`…`?V15` 连续定义；若报 IDATA 溢出，可在工程选项中把 `General Idata Stack Size` 由 `0xC0` 调到 `0xB0`（或进一步精简缓冲）。

6. 编译与校验：

   ```bash
   IarBuild.exe GenericApp.ewp -build CoordinatorEB -log all
   ```

   预期 `EXIT=0`、`0 errors`，产物在 `CC2530DB\CoordinatorEB\Exe\GenericApp.hex`。烧录前确认 `cloud_config.h` 内私钥占位已替换，且从 hex 中能检索到 `cmd=1&uid=`、`cmd=2&uid=`、`ack#` 字符串；固件含私钥，不提交仓库、不外传。

7. WiFi 模块与协调器接线：

   - 节点 11 的 HLK-RM04 用配置工具设为“无线网卡模式 / TCP 客户端”，SSID/密码为 `<WIFI_SSID>`/`<WIFI_PASSWORD>`，远端 `<CLOUD_HOST>:<CLOUD_PORT>`，串口 `9600-8-N-1`；S1 拨右配置，完成后保持右位。
   - 用公公交叉 RS232 线连接节点 05 与节点 11 的 DB9（两节点 DB9 均为母座）；两节点都上电。
   - 不改动 WiFi 模块（继续使用旧局域网参数）时，协调器发出的订阅与指令无法到达云平台。

8. 烧写协调器并联调：

   - 节点 05 CC2530 用 CC Debugger 烧入上一步的 `GenericApp.hex`，S1 拨右。
   - 观察：串口侧应能收到 `cmd=1&res=1`；云平台控制台 `ring`/`rgb` 的“订阅者”变为在线。
   - 控制端下发约定：
     - `<BUZZER_TOPIC>`：`on` / `off`，设备回 `ack#on` / `ack#off`；
     - `<RGB_TOPIC>`：`ff0000`、`00ff00`、`0000ff`、`ffffff`、`off`（或任意 6 位十六进制），设备回 `ack#<指令>`；
     - 控制端轮询主题最新消息，收到 `ack#` 后确认为执行成功，并以指令值更新状态显示。

9. 扩展其他 ZigBee 终端（同一协调器网关；下文以 07 温湿度、06 光敏、08 直流电机为例）：

   - **入网常开**：协调器进入 `DEV_ZB_COORD` 后调用 `NLME_PermitJoiningRequest(0xFF); ZDSecMgrPermitJoining(0xFF);`，否则协调器运行一段时间后新节点或重启后的终端可能无法加入 26A1 网络。所有终端 CC2530 烧对应 `EndDevice...-0X.hex`（仅按 `Sensor_Kind=0x0X` 过滤地址并转发串口），运行 S1 拨中间。
   - **07 温湿度**：AM2321 模块插到 07 号节点（原 STC 固件已支持 Modbus 读 `0x0014`，先直连 9600-8-N-1 发送 `07 03 00 14 00 02 84 69` 验证返回如 `07 03 04 02 C7 00 FB ...`，湿度 `0x02C7`=71.1%RH、温度 `0x00FB`=25.1℃）。协调器每 10 秒广播读 `0x0014`（2 个寄存器），收到 `07 03 04 HH HH TT TT CRC CRC` 后向主题 `<SENSOR_TOPIC>`（如 `dht004`）发布 `on#<温度>#<湿度>`（如 `on#25.1#71.1`）。AM2321 上电需 ≥2 s；全 `00` 的偶发失败读数可在网关中过滤不发布。
   - **06 光敏**：节点 06 CC2530 烧 `EndDevice...-06.hex`，STC 用 `06 03 00 2A 00 01 A4 75` 验证（返回如 `06 03 02 00 82 ...`，`0x0082`=130 lux）。协调器在温湿度轮询后错开约 500 ms 广播 `06 03 00 2A 00 01 A4 75`，收到 `06 03 02 LL LL CRC CRC` 后向主题 `<LUX_TOPIC>`（如 `lux006`）发布 `on#<照度>`（如 `on#543`）。
   - **08 直流电机**：STC 烧实验 11 压缩包中的 `直流电机控制.hex`（继电器由 P1.1 控制，写 `0x0048` 寄存器；该 STC 程序不校验地址，无需发 `FF 30...` 配地址），CC2530 烧 `EndDevice...-08.hex`。协调器在订阅列表追加 `<MOTOR_TOPIC>`（如 `motor008`），并在收到 `topic=<MOTOR_TOPIC>&msg=on` 时广播 `08 10 00 48 00 01 02 00 01 02 48`、`msg=off` 时广播 `08 10 00 48 00 01 02 00 02 42 49`，发送完成后向 `<MOTOR_TOPIC>` 发布 `ack#on` / `ack#off`。小车/电机指令属执行器控制，需确认周围安全。
   - **云端主题**：上述 `<SENSOR_TOPIC>`、`<LUX_TOPIC>`、`<MOTOR_TOPIC>` 需先在云平台控制台建为 TCP 主题；协调器只能收到已写入自身订阅列表的主题（`cmd=1&uid=...&topic=<BUZZER_TOPIC>,<RGB_TOPIC>,<MOTOR_TOPIC>`）。
   - **终端返回帧的过滤**：08 号 STC 会回显所发控制帧（11 字节，以 `08` 开头）；网关的传感应答汇聚逻辑需按首字节区分 `07`（9 字节温湿度）与 `06`（7 字节光敏），其余丢弃，避免误解析。
   - **指示灯**：Z-Stack HAL 中 `HalLedBlink(leds, 0, 50, 500)` 的 `0` 表示持续闪烁（500 ms 周期）；协调器广播或节点收发后 D1/D2 一直快闪属正常现象，不是故障。

## 验收标准

- 协调器工程 `IarBuild -build CoordinatorEB` 返回 `0 errors`（本页配置在 IAR EW8051 10.10.1 上已验证通过），产物 hex 可被 SmartRF Flash Programmer 识别；hex 内含订阅/发布/回执字符串（含私钥，不外传）。
- 2026-12-25 至 2026-12-26 实机联调已验证：
  - 节点 04 CC2530 与 STC 烧写成功，STC 地址配置返回 `04 30 00 04 00 01`；
  - 节点 05 协调器上电订阅 `ring,rgb,motor008`，云端显示在线并收到 `cmd=1&res=1`；
  - `<BUZZER_TOPIC>` 发 `on`/`off` 蜂鸣器启停并回 `ack#on`/`ack#off`；`<RGB_TOPIC>` 发颜色/off 灯色切换并回对应 `ack#`；
  - 07 号温湿度节点每约 10 秒上报 `dht004` 为 `on#25.x#6x.x`；06 号光敏节点每约 10 秒上报 `lux006` 为 `on#543`；08 号直流电机收到 `motor008` 的 `on`/`off` 后起停并回 `ack#on`/`ack#off`；协调器通过 11 号 WiFi 模块接入云平台，4/5/6/7/8 号同时在线；
  - 协调器启动后持续允许入网，节点重启后能重新加入 26A1 网络。
- 待补测：4/5/6/7/8/11 号全部断电重连后 60 秒内自动恢复在线、重订阅与上报；干净环境完整试跑后章节状态改为 `现行`。

## 常见问题

- **IAR 提示 `License check failed / No license found`**：当前 IAR 未激活，先在 License Manager 完成授权。
- **链接报 `Undefined external "?V1"…"?V15"`**：IAR 8.30+/10.x 与旧启动文件不兼容，按第 5 步补充虚拟寄存器定义。
- **链接报 XDATA/IDATA 溢出**：缩减新增缓冲，或将 CoordinatorEB 的 Idata 栈由 `0xC0` 改为 `0xB0`。
- **主题一直离线**：检查 WiFi 模块是否 STA 已连热点并以 TCP 客户端连到 `<CLOUD_HOST>:<CLOUD_PORT>`、节点 05/11 S1 是否都在右位、RS232 是否为交叉线、协调器是否在持续发送订阅。
- **`cmd=1&res=0`**：核对 `<CLOUD_UID>` 与主题名是否和控制台一致、无引号或空格。
- **控制无反应**：确认节点 05 与节点 04 的 PANID 一致、节点 04 两个固件都已烧写且 S1 在中间、Modbus 帧 CRC 正确；蜂鸣器/RGB 灯为独立通道，注意“全关”帧会同时清除蜂鸣器与三色灯。
- **控制端看到乱码二进制**：协调器不能把 ZigBee 返回的 Modbus 应答透传到串口，应丢弃或仅在本地解析。
- **温湿度主题停止更新**：节点 11 的 WiFi 模块被协调器占用后，该节点温湿度不再上报；如需同时保留，需要另一块独立 WiFi 模块做网桥；改用 07 号终端接 AM2321 可继续上报 `dht004`。
- **新增主题（如 `motor008`）发出后设备无反应**：确认该主题已在协调器订阅列表中（`cmd=1` 的 `topic=` 字段）并重启；只建云端主题、未改网关订阅时，协调器收不到 `cmd=2`。
- **重启后的终端/新节点无法入网**：在协调器 `DEV_ZB_COORD` 分支调用 `NLME_PermitJoiningRequest(0xFF)` 与 `ZDSecMgrPermitJoining(0xFF)` 保持入网许可。
- **节点 D1/D2 持续快闪**：`HalLedBlink(...,0,50,500)` 中 `0` 表示持续闪烁，收发广播/应答触发后常闪属正常；若要熄灭需改固件，不用当作故障。
- **偶发 `on#0.0#0.0`**：AM2321 上电或偶发读取失败时 STC 返回全 0，网关可丢弃全 0 读数不发布。

## 参考与进度

进度与决策见 [06-开发进度与决策记录](06-开发进度与决策记录.md)，章节总览见 [00-开发教程与进度索引](00-开发教程与进度索引.md)，云平台 TCP 协议见 [07-物联网云平台TCP接入与多线程保活](07-物联网云平台TCP接入与多线程保活.md)。
