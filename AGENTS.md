# 开发 Agent 接手与工作约定

在本工作区（`2026.12物联网实训`）开始新的对话或任务时，按以下顺序接手：

1. 先读 `notes/00-当前系统状态.md`：工作区阶段、服务器通道、已知限制与待确认事项的唯一事实源入口。
2. 阅读 `memory/README.md` 和 `memory/workbuddy-collaboration.md`，确认记忆规则与单 Agent 工作/验收流程。
3. 阅读 `memory/project-memory.md`，获取跨对话长期有效的项目公共记忆。
4. 按任务从 `notes/02-工程规范与治理/00-索引·工程规范与治理.md` 进入正式规范；需要接入服务器时读 `home-dev接入说明.md` 与 `notes/01-环境与服务器接入/01-服务器通道与核验记录.md`。
5. 按任务选用 `skills/工程协作/` 下的技能，入口见 `skills/README.md`；同一套技能已注册到 `.codebuddy/skills/` 供 IDE 自动发现，更新时两边同步。

## 硬性规则

- **正式事实只写一处**：当前状态、环境通道、文档治理与工作规则分别回写对应正文；其他位置只放指针。
- **单 Agent 工作流**：本工作区不启用多 Agent 协作（多 Agent 分工与相关技能已关闭）；任务由当前对话的 Agent 独立完成，按 `memory/workbuddy-collaboration.md` 执行。
- **对话记忆**：有决策、交付或坑时，每个新对话在 `memory/conversations/<YYYY-MM-DD>/` 建一个独立文件（按北京时间分目录），文件名 `YYYY-MM-DD-<简短主题>.md`，收尾时合并成一版。纯讲解、查目录、读代码、讨论未落地的只读任务不建文件，并在结果里说明。
- **公共记忆**：`memory/project-memory.md` 只收跨对话长期有效、经所有者复核的稳定事实；未获所有者确认不得自行写入。提名与写入流程见 `memory/workbuddy-collaboration.md` 第四节。
- **文档检查**：改动 `notes/` 后运行 `python tools/check_docs.py --root . --config tools/docs-governance.json`；新增或改名文档时同步索引与相对链接。
- **教程编写**：编写或更新 `notes/03-开发教程与进度/` 前先读 [教程编写规范](notes/02-工程规范与治理/03-教程编写规范.md)；该规范对后续所有对话长期有效。
- **服务器与开发边界**：本工作区的用途是经 `home-dev` 跳板在 PVE `192.168.111.3` 上**新建一台开发专用虚拟机**。现有 VM117（`cyan-carp` / `powersystem-prod`，`192.168.111.103`）属于 PowerSystem 生产环境，**严禁触碰、修改、重启、删除或复用**。默认只读检查；新建虚拟机、写入、发布、重启、删除等动作必须获得当次明确授权，并按 `separate-development-environments` 先核对目标环境与主机身份。
- **凭据**：不读取、记录或输出密码、令牌、私钥及未脱敏的隐私数据；不把凭据写入仓库、文档、记忆或任务消息。
- **验证与交付**：按 `verify-engineering-deliverables` 区分实现、验证、验收、实际启用与观察状态；交付回执写清通过项、阻塞项、剩余缺口与证据位置。

## 当前项目状态

本工作区已完成初始化：服务器接入说明、文档治理、单 Agent 工作流与记忆框架就绪；开发虚拟机 **VM119 `ubuntu-dev`**（`192.168.111.120`，Ubuntu 22.04.5 LTS，4 vCPU / 8GB / 40GB）已创建并运行，登录 `ssh -J home-dev ubuntu@192.168.111.120`；已配置 Ubuntu 默认 GNOME 中文桌面 + xrdp（为 `ubuntu` 设置密码后经 SSH 隧道远程桌面访问）；`src/` 含 `hello.c` 与物联网云平台 TCP 接入示例 `tcp_client.c`（多线程订阅、心跳保活与周期发布，私钥不入库）；教程目录含 5 个环境搭建章节与第 07 章 TCP 接入示例。正式业务项目的技术栈、模块目录与验收标准待定，确定后回写 `notes/00-当前系统状态.md` 与对应 README。
