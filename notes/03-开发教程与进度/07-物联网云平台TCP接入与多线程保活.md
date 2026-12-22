---
status: 草稿
scope: 第七章：物联网云平台 TCP 接入、主题订阅与多线程保活
updated: 2026-12-22
---

# 07 物联网云平台 TCP 接入与多线程保活

本章以公开物联网云平台的 TCP 协议为例，在 [03](03-编译运行Hello-World示例.md) 的基础上实现：TCP 连接、主题订阅、多线程收发与定时心跳。平台账号、私钥、主题名与连接地址均为占位示例，按实际服务替换。

## 学习目标

- 用 `getaddrinfo` 解析云平台域名并建立 TCP 连接。
- 按平台协议拼装订阅报文，一次订阅多个主题。
- 用独立线程接收消息、主线程定时发送心跳，实现并发保活。
- 私钥不写入源码，从环境变量或本地配置读取，并在日志中脱敏。

## 前置条件

- 已完成 [03-编译运行Hello-World示例](03-编译运行Hello-World示例.md)，`src` 目录可编译运行 C 程序。
- 编译环境支持 `-pthread`（Ubuntu 安装 `build-essential` 后默认具备）。
- 已取得云平台的连接地址、TCP 端口、用户私钥（`UID`）与至少一个主题名。

## 操作步骤

1. 约定占位符，后续命令中的尖括号内容均需按实际值替换：

   | 占位符 | 含义 | 示例格式 |
   | --- | --- | --- |
   | `<COURSE_DIR>` | 课程目录 | 自定义路径 |
   | `<CLOUD_HOST>` | 云平台连接域名 | 服务商控制台给出 |
   | `<CLOUD_PORT>` | TCP 端口字符串 | 十进制数字 |
   | `<CLOUD_UID>` | 用户私钥 | 服务商控制台给出 |
   | `<TOPIC_1>`、`<TOPIC_2>` | 主题名 | 自定义标识 |

2. 在 `<COURSE_DIR>/src` 下建立本地配置模板。真实私钥只写入 `.env`，该文件加入 `.gitignore`，不进入版本库：

   ```bash
   cd <COURSE_DIR>/src
   cat > .env.example <<'EOF'
   CLOUD_UID=<CLOUD_UID>
   # CLOUD_HEARTBEAT=60
   EOF
   cp .env.example .env
   ```

   用编辑器把 `.env` 中的 `<CLOUD_UID>` 替换为实际私钥。等号两侧不留空格，不加引号。

   在 `<COURSE_DIR>/.gitignore` 中增加：

   ```text
   /src/.env
   /src/tcp_client
   ```

3. 新建 `tcp_client.c`，完整内容如下：

   ```c
   #include <stdio.h>
   #include <stdlib.h>
   #include <string.h>
   #include <unistd.h>
   #include <signal.h>
   #include <errno.h>
   #include <pthread.h>
   #include <sys/types.h>
   #include <sys/socket.h>
   #include <netdb.h>

   #define CLOUD_HOST         "<CLOUD_HOST>"
   #define CLOUD_PORT         "<CLOUD_PORT>"
   #define CLOUD_TOPICS       "<TOPIC_1>,<TOPIC_2>"
   #define DEFAULT_HEARTBEAT  60

   static int tcp_socket = -1;

   /* 打印服务器消息时脱敏 UID，避免私钥进入日志 */
   static void print_message(const char *msg)
   {
       char safe[1024];
       strncpy(safe, msg, sizeof(safe) - 1);
       safe[sizeof(safe) - 1] = '\0';

       char *p = strstr(safe, "uid=");
       if (p != NULL) {
           char *end = strchr(p, '&');
           if (end != NULL) {
               memmove(p + 8, end, strlen(end) + 1);
               memcpy(p + 4, "****", 4);
           } else {
               memcpy(p + 4, "****", 4);
               p[8] = '\0';
           }
       }
       printf("收到消息: %s\n", safe);
   }

   /* 接收线程：专职读取服务器下发的消息 */
   static void *recv_thread(void *arg)
   {
       (void)arg;
       char buf[1024];

       while (1) {
           memset(buf, 0, sizeof(buf));
           ssize_t n = recv(tcp_socket, buf, sizeof(buf) - 1, 0);
           if (n <= 0) {
               printf("服务器断开连接，接收线程退出\n");
               break;
           }
           buf[n] = '\0';
           print_message(buf);
       }
       return NULL;
   }

   int main(void)
   {
       /* 私钥优先从环境变量读取，其次从当前目录 .env 读取 */
       char uid_buf[128] = {0};
       const char *uid = getenv("CLOUD_UID");
       if (uid == NULL || uid[0] == '\0') {
           FILE *fp = fopen(".env", "r");
           if (fp != NULL) {
               char line[256];
               while (fgets(line, sizeof(line), fp) != NULL) {
                   if (strncmp(line, "CLOUD_UID=", 10) == 0) {
                       strncpy(uid_buf, line + 10, sizeof(uid_buf) - 1);
                       uid_buf[strcspn(uid_buf, "\r\n")] = '\0';
                       break;
                   }
               }
               fclose(fp);
           }
           uid = uid_buf;
       }
       if (uid[0] == '\0') {
           fprintf(stderr, "错误：请在 .env 中设置 CLOUD_UID，或设置环境变量 CLOUD_UID\n");
           return -1;
       }

       /* 心跳间隔，默认 60 秒；可用 CLOUD_HEARTBEAT 覆盖 */
       int heartbeat = DEFAULT_HEARTBEAT;
       const char *hb = getenv("CLOUD_HEARTBEAT");
       if (hb != NULL && atoi(hb) > 0) {
           heartbeat = atoi(hb);
       }

       /* 1. 解析服务器域名 */
       struct addrinfo hints = {0};
       struct addrinfo *res = NULL;
       hints.ai_family = AF_INET;
       hints.ai_socktype = SOCK_STREAM;
       int ret = getaddrinfo(CLOUD_HOST, CLOUD_PORT, &hints, &res);
       if (ret != 0) {
           fprintf(stderr, "getaddrinfo 失败: %s\n", gai_strerror(ret));
           return -1;
       }

       /* 2. 创建 TCP 套接字 */
       tcp_socket = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
       if (tcp_socket == -1) {
           perror("socket create fail");
           freeaddrinfo(res);
           return -1;
       }

       /* 3. 连接服务器 */
       if (connect(tcp_socket, res->ai_addr, res->ai_addrlen) == -1) {
           perror("connect fail");
           close(tcp_socket);
           freeaddrinfo(res);
           return -1;
       }
       freeaddrinfo(res);
       printf("已连接 %s:%s\n", CLOUD_HOST, CLOUD_PORT);

       /* 服务器断开时 send 会触发 SIGPIPE，改为检查返回值 */
       signal(SIGPIPE, SIG_IGN);

       /* 4. 订阅主题（一次最多可订阅 8 个主题） */
       char cmd[512];
       snprintf(cmd, sizeof(cmd), "cmd=1&uid=%s&topic=%s\r\n", uid, CLOUD_TOPICS);
       if (send(tcp_socket, cmd, strlen(cmd), 0) == -1) {
           perror("send subscribe fail");
           close(tcp_socket);
           return -1;
       }
       printf("已发送订阅: topic=%s\n", CLOUD_TOPICS);

       /* 5. 创建接收线程，专职收消息 */
       pthread_t tid;
       ret = pthread_create(&tid, NULL, recv_thread, NULL);
       if (ret != 0) {
           fprintf(stderr, "pthread_create 失败: %s\n", strerror(ret));
           close(tcp_socket);
           return -1;
       }
       pthread_detach(tid);
       printf("接收线程已启动\n");

       /* 6. 主线程定时发送心跳保活 */
       while (1) {
           sleep(heartbeat);
           if (send(tcp_socket, "ping\r\n", 6, 0) == -1) {
               perror("send heartbeat fail");
               break;
           }
           printf("已发送心跳 ping\n");
       }

       close(tcp_socket);
       return 0;
   }
   ```

   协议要点：字段用 `&` 分隔，每条指令以 `\r\n` 结尾；`cmd=1` 为订阅，成功返回 `cmd=1&res=1`；任意以 `\r\n` 结尾的数据都算心跳，建议 60 秒发送一次，超过 65 秒未发送会掉线。

4. 编译并前台验证：

   ```bash
   cd <COURSE_DIR>/src
   gcc -Wall -Wextra -pthread tcp_client.c -o tcp_client
   ./tcp_client
   ```

   预期输出：

   ```text
   已连接 <CLOUD_HOST>:<CLOUD_PORT>
   已发送订阅: topic=<TOPIC_1>,<TOPIC_2>
   接收线程已启动
   收到消息: cmd=1&res=1
   ```

   `cmd=1&res=1` 表示订阅成功。在云平台页面向 `<TOPIC_1>` 发送消息，终端应显示脱敏后的 `cmd=2&uid=****&topic=<TOPIC_1>&msg=<MESSAGE>`。

5. 后台常驻运行（关闭终端后仍保持在线）：

   ```bash
   nohup stdbuf -oL -eL ./tcp_client > /tmp/tcp_client.log 2>&1 &
   echo $! > /tmp/tcp_client.pid
   tail -f /tmp/tcp_client.log
   ```

   `tail -f` 实时显示消息与心跳；按 `Ctrl+C` 退出查看，不影响客户端。停止客户端：

   ```bash
   kill $(cat /tmp/tcp_client.pid)
   ```

## 验收标准

- `gcc -Wall -Wextra -pthread tcp_client.c -o tcp_client` 编译通过，无警告。
- 前台运行输出 `cmd=1&res=1`，两个主题均订阅成功。
- 云平台页面显示订阅者在线；向主题发送消息后终端出现对应的 `cmd=2` 消息，且 `uid` 显示为 `****`。
- 后台运行时日志每 60 秒出现一次 `已发送心跳 ping`，主题保持在线。
- `.env` 被 `.gitignore` 排除，`git status` 不显示该文件；源码中无私钥明文。

## 常见问题

- **订阅返回 `cmd=1&res=0`**：检查私钥是否正确、是否完整（无空格、无引号）、主题名是否与控制台一致。
- **连接成功但很快离线**：确认进程未被 `timeout` 类命令终止，心跳是否按 60 秒发送；需要常驻时用 `nohup` 后台运行。
- **日志出现明文 UID**：确认使用的是本章的 `print_message()` 而不是直接 `printf`；清理历史日志后再运行。
- **编译报 `undefined reference to pthread_create`**：编译命令缺少 `-pthread`。
- **域名解析失败**：检查 `<CLOUD_HOST>` 是否填写正确，网络是否可访问外网 DNS。

## 参考与进度

进度与决策见 [06-开发进度与决策记录](06-开发进度与决策记录.md)，章节总览见 [00-开发教程与进度索引](00-开发教程与进度索引.md)。
