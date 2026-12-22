---
status: 草稿
scope: 第二章：SSH 免密登录与远程编辑器开发环境
updated: 2026-12-21
---

# 02 配置 SSH 与远程开发环境

## 学习目标

- 在虚拟机里启用 SSH 服务，本机免密码登录。
- 用编辑器远程打开虚拟机里的工程目录。

## 前置条件

- 已完成 [01-从零搭建本地虚拟机与Linux环境](01-从零搭建本地虚拟机与Linux环境.md)。
- 知道虚拟机 IP（`<VM_IP>`）和用户名（`<student>`）。
- 本机有 OpenSSH 客户端：Windows 10/11 通常自带（PowerShell 执行 `ssh -V` 可确认），否则在「设置 → 应用 → 可选功能」中安装。

## 操作步骤

1. 在虚拟机中确认 SSH 服务运行：

   ```bash
   sudo apt install -y openssh-server
   sudo systemctl enable --now ssh
   systemctl is-active ssh
   ```

   最后一行应输出 `active`。

2. 在本机生成密钥（已有可跳过）：

   ```bash
   ssh-keygen -t ed25519
   ```

   一路回车，不设密码短语。

3. 把公钥复制到虚拟机（按提示输入一次虚拟机密码，首次连接确认指纹输入 `yes`）：

   ```bash
   ssh-copy-id <student>@<VM_IP>
   ```

   若提示找不到 `ssh-copy-id`（Windows 常见），改用下面命令。PowerShell：

   ```powershell
   type $env:USERPROFILE\.ssh\id_ed25519.pub | ssh <student>@<VM_IP> "mkdir -p ~/.ssh && chmod 700 ~/.ssh && cat >> ~/.ssh/authorized_keys && chmod 600 ~/.ssh/authorized_keys"
   ```

   Git Bash/Linux/macOS：

   ```bash
   cat ~/.ssh/id_ed25519.pub | ssh <student>@<VM_IP> "mkdir -p ~/.ssh && chmod 700 ~/.ssh && cat >> ~/.ssh/authorized_keys && chmod 600 ~/.ssh/authorized_keys"
   ```

4. 测试免密登录：

   ```bash
   ssh <student>@<VM_IP> "hostname; whoami"
   ```

   应输出虚拟机主机名和用户名，不再要求密码。

5. 可选：在 `~/.ssh/config`（Windows 对应 `C:\Users\<用户名>\.ssh\config`）加别名：

   ```text
   Host class-vm
       HostName <VM_IP>
       User <student>
       IdentityFile ~/.ssh/id_ed25519
   ```

   之后用 `ssh class-vm` 登录。

6. 用 VS Code 远程开发：
   - 在本机安装 VS Code 与 `Remote - SSH` 扩展。
   - 通过 Remote-SSH 连接 `<student>@<VM_IP>`。
   - 在远程窗口（标题显示 `SSH: <VM_IP>`）中安装 C/C++ 扩展（`ms-vscode.cpptools`）。

## 验收标准

- `ssh <student>@<VM_IP> "hostname; whoami"` 免密成功。
- VS Code 能远程打开目录，并显示 `SSH: <VM_IP>`。
- 远程窗口中已安装 C/C++ 扩展。

## 常见问题

- **没有 `ssh-copy-id`**：使用步骤 3 的替代命令。
- **连接超时**：确认虚拟机已开机、SSH 服务 active、IP 正确；首次连接需下载远程组件，可在设置中增大 `remote.SSH.connectTimeout`。
- **仍要求密码**：确认虚拟机 `~/.ssh/authorized_keys` 含本机公钥，且 `~/.ssh` 权限 700、`authorized_keys` 权限 600。
- **扩展装到了本机**：远程扩展需在远程窗口中安装。

## 参考与进度

进度与决策见 [06-开发进度与决策记录](06-开发进度与决策记录.md)。
