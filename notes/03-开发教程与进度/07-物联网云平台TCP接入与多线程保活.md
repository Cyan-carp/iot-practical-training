---
status: 草稿
scope: 第七章：物联网云平台 TCP 接入、主题订阅与多线程保活
updated: 2026-12-26
---

# 07 物联网云平台 TCP 接入与多线程保活

本章以公开物联网云平台的 TCP 协议为例，在 [03](03-编译运行Hello-World示例.md) 的基础上实现：TCP 连接、主题订阅、多线程收发、按周期发布传感器数据与定时心跳。平台账号、私钥、主题名与连接地址均为占位示例，按实际服务替换。

## 学习目标

- 用 `getaddrinfo` 解析云平台域名并建立 TCP 连接。
- 按平台协议拼装订阅与发布报文，一次订阅多个主题。
- 用独立线程接收消息、独立线程按周期发布传感器数据、主线程定时发送心跳，实现并发保活；多线程共享 socket 时加锁避免报文交错。
- 传感器主题由设备端周期发布，控制主题由控制端下发，设备端不随机发布控制主题以免覆盖开关状态。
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
   | `<TOPIC_1>` | 传感器主题（本端周期发布） | 自定义标识 |
   | `<TOPIC_2>` | 控制主题（控制端下发 on/off） | 自定义标识 |

2. 在 `<COURSE_DIR>/src` 下建立本地配置模板。真实私钥只写入 `.env`，该文件加入 `.gitignore`，不进入版本库：

   ```bash
   cd <COURSE_DIR>/src
   cat > .env.example <<'EOF'
   CLOUD_UID=<CLOUD_UID>
   # CLOUD_HEARTBEAT=60
   # CLOUD_PUBLISH=10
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
   #include <time.h>
   #include <sys/types.h>
   #include <sys/socket.h>
   #include <netdb.h>

   #define CLOUD_HOST         "<CLOUD_HOST>"
   #define CLOUD_PORT         "<CLOUD_PORT>"
   #define CLOUD_TOPICS       "<TOPIC_1>,<TOPIC_2>"
   #define CLOUD_SENSOR_TOPIC "<TOPIC_1>"
   #define CLOUD_CTRL_TOPIC   "<TOPIC_2>"
   #define DEFAULT_HEARTBEAT  60
   #define DEFAULT_PUBLISH    10

   static int tcp_socket = -1;
   static char g_uid[128] = {0};
   static pthread_mutex_t send_mutex = PTHREAD_MUTEX_INITIALIZER;

   /* 多线程共享同一 socket，加锁发送，避免报文交错 */
   static int safe_send(const char *data)
   {
       pthread_mutex_lock(&send_mutex);
       ssize_t n = send(tcp_socket, data, strlen(data), 0);
       pthread_mutex_unlock(&send_mutex);
       return (n == -1) ? -1 : 0;
   }

   /* 打印服务器消息时脱敏所有 uid，避免粘包时私钥漏进日志 */
   static void print_message(const char *msg)
   {
       char safe[1024];
       strncpy(safe, msg, sizeof(safe) - 1);
       safe[sizeof(safe) - 1] = '\0';

       char *p = safe;
       while ((p = strstr(p, "uid=")) != NULL) {
           char *val = p + 4;
           char *end = strchr(val, '&');
           if (end == NULL) {
               end = val + strlen(val);
           }
           if (end - val > 4) {
               memmove(val + 4, end, strlen(end) + 1);
               memcpy(val, "****", 4);
               p = val + 4;
           } else {
               p = end;
           }
       }
       printf("收到消息: %s\n", safe);
   }

   /* 从推送报文中提取字段值（如 topic=<TOPIC_2>&msg=on） */
   static void extract_field(const char *msg, const char *key, char *out, size_t size)
   {
       out[0] = '\0';
       const char *p = strstr(msg, key);
       if (p == NULL) {
           return;
       }
       p += strlen(key);
       size_t i = 0;
       while (*p != '\0' && *p != '&' && *p != '\r' && *p != '\n' && i + 1 < size) {
           out[i++] = *p++;
       }
       out[i] = '\0';
   }

   /* 处理服务器推送：回显脱敏消息，并对控制主题给出终端响应 */
   static void handle_message(const char *msg)
   {
       print_message(msg);

       char topic[64];
       char payload[256];
       extract_field(msg, "topic=", topic, sizeof(topic));
       extract_field(msg, "msg=", payload, sizeof(payload));
       if (topic[0] == '\0') {
           return;
       }

       if (strcmp(topic, CLOUD_CTRL_TOPIC) == 0) {
           if (strcmp(payload, "on") == 0) {
               printf("终端响应: 控制主题已打开 (topic=%s msg=on)\n", topic);
           } else if (strcmp(payload, "off") == 0) {
               printf("终端响应: 控制主题已关闭 (topic=%s msg=off)\n", topic);
           } else {
               printf("终端响应: 收到控制主题消息 msg=%s\n", payload);
           }
       } else if (strcmp(topic, CLOUD_SENSOR_TOPIC) == 0) {
           printf("终端响应: 收到传感器主题消息 msg=%s\n", payload);
       }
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
           handle_message(buf);
       }
       return NULL;
   }

   /* 发布线程：每 interval 秒只向传感器主题发布数据；控制主题由控制端下发，避免覆盖开关状态 */
   static void *publish_thread(void *arg)
   {
       int interval = *(int *)arg;
       srand((unsigned int)time(NULL) ^ (unsigned int)pthread_self());

       char cmd[512];
       char msg[128];

       while (1) {
           /* 温湿度用随机数模拟，按 on#温度#湿度 格式发送（# 分隔，温度浮点、湿度整数） */
           float temp = 20.0f + (rand() % 151) / 10.0f;
           unsigned int humi = 40 + rand() % 41;
           snprintf(msg, sizeof(msg), "on#%f#%u", temp, humi);
           snprintf(cmd, sizeof(cmd), "cmd=2&uid=%s&topic=%s&msg=%s\r\n",
                    g_uid, CLOUD_SENSOR_TOPIC, msg);
           if (safe_send(cmd) == -1) {
               perror("publish sensor fail");
               break;
           }
           printf("已发布传感器数据: topic=%s msg=%s\n", CLOUD_SENSOR_TOPIC, msg);

           sleep(interval);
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
       strncpy(g_uid, uid, sizeof(g_uid) - 1);
       g_uid[sizeof(g_uid) - 1] = '\0';

       /* 心跳与发布间隔，均可用环境变量覆盖 */
       int heartbeat = DEFAULT_HEARTBEAT;
       const char *hb = getenv("CLOUD_HEARTBEAT");
       if (hb != NULL && atoi(hb) > 0) {
           heartbeat = atoi(hb);
       }
       int publish_interval = DEFAULT_PUBLISH;
       const char *pi = getenv("CLOUD_PUBLISH");
       if (pi != NULL && atoi(pi) > 0) {
           publish_interval = atoi(pi);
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
       snprintf(cmd, sizeof(cmd), "cmd=1&uid=%s&topic=%s\r\n", g_uid, CLOUD_TOPICS);
       if (safe_send(cmd) == -1) {
           perror("send subscribe fail");
           close(tcp_socket);
           return -1;
       }
       printf("已发送订阅: topic=%s\n", CLOUD_TOPICS);

       /* 5. 创建接收线程与发布线程 */
       pthread_t recv_tid, pub_tid;
       ret = pthread_create(&recv_tid, NULL, recv_thread, NULL);
       if (ret != 0) {
           fprintf(stderr, "pthread_create(recv) 失败: %s\n", strerror(ret));
           close(tcp_socket);
           return -1;
       }
       pthread_detach(recv_tid);

       ret = pthread_create(&pub_tid, NULL, publish_thread, &publish_interval);
       if (ret != 0) {
           fprintf(stderr, "pthread_create(publish) 失败: %s\n", strerror(ret));
           close(tcp_socket);
           return -1;
       }
       pthread_detach(pub_tid);
       printf("接收线程与发布线程已启动（传感器发布周期 %d 秒，控制主题由控制端下发）\n", publish_interval);

       /* 6. 主线程定时发送心跳保活 */
       while (1) {
           sleep(heartbeat);
           if (safe_send("ping\r\n") == -1) {
               perror("send heartbeat fail");
               break;
           }
           printf("已发送心跳 ping\n");
       }

       close(tcp_socket);
       return 0;
   }
   ```

   协议要点：字段用 `&` 分隔，每条指令以 `\r\n` 结尾；`cmd=1` 为订阅，成功返回 `cmd=1&res=1`；`cmd=2` 为向主题发布消息；任意以 `\r\n` 结尾的数据都算心跳，建议 60 秒发送一次，超过 65 秒未发送会掉线。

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
   接收线程与发布线程已启动（传感器发布周期 10 秒，控制主题由控制端下发）
   已发布传感器数据: topic=<TOPIC_1> msg=on#23.500000#56
   收到消息: cmd=1&res=1
   ```

   `cmd=1&res=1` 表示订阅成功；发布线程每 10 秒向 `<TOPIC_1>` 发布一条 `on#温度#湿度` 数据。在云平台页面向 `<TOPIC_2>` 发送消息，终端应显示脱敏后的 `cmd=2&uid=****&topic=<TOPIC_2>&msg=<MESSAGE>` 及对应的「终端响应」行。除在云平台页面查看消息外，也可自行开发设计小程序读取主题数据并展示。

5. 后台常驻运行（关闭终端后仍保持在线）：

   ```bash
   nohup stdbuf -oL -eL ./tcp_client > /tmp/tcp_client.log 2>&1 &
   echo $! > /tmp/tcp_client.pid
   tail -f /tmp/tcp_client.log
   ```

   `tail -f` 实时显示消息、发布与心跳；按 `Ctrl+C` 退出查看，不影响客户端。停止客户端：

   ```bash
   kill $(cat /tmp/tcp_client.pid)
   ```

## 验收标准

- `gcc -Wall -Wextra -pthread tcp_client.c -o tcp_client` 编译通过，无警告。
- 前台运行输出 `cmd=1&res=1`，两个主题均订阅成功，并打印「接收线程与发布线程已启动」。
- 每 10 秒出现一次「已发布传感器数据」，且消息体为 `on#温度#湿度` 格式；`<TOPIC_2>` 不会被本端随机发布覆盖。
- 云平台页面显示订阅者在线；向 `<TOPIC_2>` 发送消息后终端出现对应的 `cmd=2` 消息与「终端响应」，且 `uid` 显示为 `****`。
- 后台运行时日志每 60 秒出现一次 `已发送心跳 ping`，主题保持在线。
- `.env` 被 `.gitignore` 排除，`git status` 不显示该文件；源码中无私钥明文。

## 常见问题

- **订阅返回 `cmd=1&res=0`**：检查私钥是否正确、是否完整（无空格、无引号）、主题名是否与控制台一致。
- **连接成功但很快离线**：确认进程未被 `timeout` 类命令终止，心跳是否按 60 秒发送；需要常驻时用 `nohup` 后台运行。
- **日志出现明文 UID**：确认使用的是本章的 `print_message()` 而不是直接 `printf`；清理历史日志后再运行。
- **控制主题状态被随机覆盖**：确认发布线程只向传感器主题 `<TOPIC_1>` 发布，控制主题 `<TOPIC_2>` 只由控制端下发。
- **编译报 `undefined reference to pthread_create`**：编译命令缺少 `-pthread`。
- **域名解析失败**：检查 `<CLOUD_HOST>` 是否填写正确，网络是否可访问外网 DNS。

## 参考与进度

进度与决策见 [06-开发进度与决策记录](06-开发进度与决策记录.md)，章节总览见 [00-开发教程与进度索引](00-开发教程与进度索引.md)。
