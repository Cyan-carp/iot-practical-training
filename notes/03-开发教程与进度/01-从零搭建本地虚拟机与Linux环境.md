---
status: 草稿
scope: 第一章：从零搭建本地虚拟机与 Linux 基础环境
updated: 2026-12-21
---

# 01 从零搭建本地虚拟机与 Linux 环境

## 学习目标

- 在本机安装虚拟机软件并创建一台 Linux 虚拟机。
- 完成用户、网络与基础工具检查，为后续 SSH 与开发做准备。
- 建立一个可回滚的快照。

## 前置条件

- 一台可运行虚拟机的电脑，建议至少 8 GB 内存、30 GB 可用磁盘（虚拟机磁盘可动态分配，实际占用约 10–15 GB）。
- 可联网下载虚拟机软件与 Ubuntu 22.04 LTS 镜像。

## 操作步骤

1. 安装虚拟机软件（VMware Workstation 17 或 VirtualBox），按向导完成。
2. 用 Ubuntu 22.04 LTS 镜像新建虚拟机，建议配置：2 vCPU、4 GB 内存、40 GB 磁盘（动态分配）、NAT 网络。
3. 安装系统并创建普通用户。本教程用 `<student>` 指代该用户名，后续命令中的 `<student>` 均替换为实际用户名。
4. 打开终端，安装基础工具：

   ```bash
   sudo apt update
   sudo apt install -y openssh-server build-essential gdb file
   ```

5. 检查主机名、用户名与 IP，记下 IP（后续用 `<VM_IP>` 指代）：

   ```bash
   hostname
   whoami
   ip -4 -br addr show scope global
   ```

6. 确认编译器可用：

   ```bash
   gcc --version
   ```

7. 在虚拟机软件中创建快照，命名为「初始环境」，用于出错时回滚：
   - VMware：菜单「虚拟机 → 快照 → 拍摄快照」。
   - VirtualBox：菜单「控制 → 生成备份」。

## 验收标准

- `gcc --version` 打印版本号（Ubuntu 22.04 通常为 11.x）。
- `ip -4 -br addr show scope global` 能看到一个可记录的内网 IP。
- 虚拟机已有「初始环境」快照。

## 常见问题

- **IP 找不到**：确认网络为 NAT 或桥接，网卡已启用。
- **重启后 IP 变了**：NAT/桥接地址由 DHCP 分配，重启后重新用 `ip` 查询并更新 SSH 配置。
- **sudo 需要密码**：输入安装系统时设置的密码即可，终端不回显。

## 参考与进度

进度与决策见 [06-开发进度与决策记录](06-开发进度与决策记录.md)。
