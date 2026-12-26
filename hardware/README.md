# hardware 目录说明

本目录保存实验箱配套固件、工程源码、工具链与参考资料。公开仓库只收录可公开的源码与工程文本；体积大、含真实私钥或涉及商业授权的内容不入库，需自行准备。

## 已入库

- `zigbee/ZStack-CC2530-2.5.0/`：TI Z-Stack 2.5.0 源码与 `Projects/zstack/Samples/GenericAppV2.3/` 协调器网关工程（`Source/GenericApp.c`、`Source/bemfa_config.h` 等）。
- `stc/day04/代码/`、`stc/day06/代码/`：STC、AM2321 WiFi 与 libjpeg 相关源码。

## 未入库（需自备）

- `iar/EW8051-10.10/`：IAR EW8051 10.10 商用安装包与授权，自行安装（教程第 08 章要求 IAR EW8051 8.10 或 10.10）。
- `firmware/`：已编译 hex 固件，内含真实巴法云 UID，不外传；按教程自行编译烧录。
- `stc/day04/工具/`、`图示/`、`笔记/`、`资料/`、`day04(1).zip`，`stc/day06/笔记/`、`资料/`：烧录工具与课程资料包。
- `zigbee/.../Tools/`、`Projects/zstack/Libraries/`、工程编译中间产物（`List/`、`Obj/`、`Exe/`）与示例 OTA 证书。

## 私钥配置

`zigbee/.../GenericAppV2.3/Source/bemfa_config.h` 的 `BEMFA_UID`、`stc/day04/代码/AM2321_WiFi_Bemfa/src/config.h` 的 `LAB_UID` 均为占位符 `YOUR_BEMFA_UID`。烧录前在本机替换为自己的巴法云私钥，不要把真实值提交进仓库。
