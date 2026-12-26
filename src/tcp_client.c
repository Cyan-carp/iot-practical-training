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

#define BEMFA_HOST           "tcp.bemfa.com"
#define BEMFA_PORT           "8344"
#define BEMFA_TOPICS         "led002,dht004,ring,rgb,lux006,motor008"
#define BEMFA_SENSOR_TOPIC   "dht004"
#define BEMFA_LUX_TOPIC      "lux006"
#define BEMFA_MOTOR_TOPIC    "motor008"
#define BEMFA_LED_TOPIC      "led002"
#define BEMFA_RING_TOPIC     "ring"
#define BEMFA_RGB_TOPIC      "rgb"
#define DEFAULT_HEARTBEAT    60
#define DEFAULT_PUBLISH      10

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

/* 从推送报文中提取字段值（如 topic=led002&msg=on） */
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

/* 处理服务器推送：回显脱敏消息，并对灯光、蜂鸣器、RGB 控制给出终端响应 */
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

    if (strcmp(topic, BEMFA_LED_TOPIC) == 0) {
        if (strcmp(payload, "on") == 0) {
            printf("终端响应: 灯光已打开 (topic=%s msg=on)\n", topic);
        } else if (strcmp(payload, "off") == 0) {
            printf("终端响应: 灯光已关闭 (topic=%s msg=off)\n", topic);
        } else {
            printf("终端响应: 收到灯光主题消息 msg=%s\n", payload);
        }
    } else if (strcmp(topic, BEMFA_SENSOR_TOPIC) == 0) {
        printf("终端响应: 收到传感器主题消息 msg=%s\n", payload);
    } else if (strcmp(topic, BEMFA_LUX_TOPIC) == 0) {
        printf("终端响应: 光敏主题消息 msg=%s\n", payload);
    } else if (strcmp(topic, BEMFA_MOTOR_TOPIC) == 0) {
        if (strcmp(payload, "on") == 0) {
            printf("终端响应: 直流电机已开启 (topic=%s msg=on)\n", topic);
        } else if (strcmp(payload, "off") == 0) {
            printf("终端响应: 直流电机关闭 (topic=%s msg=off)\n", topic);
        } else {
            printf("终端响应: 收到电机主题消息 msg=%s\n", payload);
        }
    } else if (strcmp(topic, BEMFA_RING_TOPIC) == 0) {
        if (strcmp(payload, "on") == 0) {
            printf("终端响应: 蜂鸣器已开启 (topic=%s msg=on)\n", topic);
        } else if (strcmp(payload, "off") == 0) {
            printf("终端响应: 蜂鸣器已关闭 (topic=%s msg=off)\n", topic);
        } else {
            printf("终端响应: 收到蜂鸣器主题消息 msg=%s\n", payload);
        }
    } else if (strcmp(topic, BEMFA_RGB_TOPIC) == 0) {
        if (strcmp(payload, "on") == 0) {
            printf("终端响应: RGB 灯已开启 (topic=%s msg=on)\n", topic);
        } else if (strcmp(payload, "off") == 0) {
            printf("终端响应: RGB 灯已关闭 (topic=%s msg=off)\n", topic);
        } else {
            printf("终端响应: RGB 灯颜色 msg=%s (topic=%s)\n", payload, topic);
        }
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

/* 发布线程：每 interval 秒只向传感器主题发布数据；灯光主题由小程序/控制端下发，避免随机覆盖开关状态 */
static void *publish_thread(void *arg)
{
    int interval = *(int *)arg;
    srand((unsigned int)time(NULL) ^ (unsigned int)pthread_self());

    char cmd[512];
    char msg[128];

    while (1) {
        /* 温湿度用随机数模拟，按小程序格式 on#温度#湿度 发送（# 分隔，温度浮点、湿度整数） */
        float temp = 20.0f + (rand() % 151) / 10.0f;
        unsigned int humi = 40 + rand() % 41;
        snprintf(msg, sizeof(msg), "on#%f#%u", temp, humi);
        snprintf(cmd, sizeof(cmd), "cmd=2&uid=%s&topic=%s&msg=%s\r\n",
                 g_uid, BEMFA_SENSOR_TOPIC, msg);
        if (safe_send(cmd) == -1) {
            perror("publish sensor fail");
            break;
        }
        printf("已发布传感器数据: topic=%s msg=%s\n", BEMFA_SENSOR_TOPIC, msg);

        sleep(interval);
    }
    return NULL;
}

int main(void)
{
    /* 私钥优先从环境变量读取，其次从当前目录 .env 文件读取（不写入源码） */
    char uid_buf[128] = {0};
    const char *uid = getenv("BEMFA_UID");
    if (uid == NULL || uid[0] == '\0') {
        FILE *fp = fopen(".env", "r");
        if (fp != NULL) {
            char line[256];
            while (fgets(line, sizeof(line), fp) != NULL) {
                if (strncmp(line, "BEMFA_UID=", 10) == 0) {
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
        fprintf(stderr, "错误：请在 .env 中设置 BEMFA_UID，或设置环境变量 BEMFA_UID\n");
        return -1;
    }
    strncpy(g_uid, uid, sizeof(g_uid) - 1);
    g_uid[sizeof(g_uid) - 1] = '\0';

    /* 心跳与发布间隔，均可用环境变量覆盖；BEMFA_PUBLISH=0 关闭随机传感器发布 */
    int heartbeat = DEFAULT_HEARTBEAT;
    const char *hb = getenv("BEMFA_HEARTBEAT");
    if (hb != NULL && atoi(hb) > 0) {
        heartbeat = atoi(hb);
    }
    int publish_enabled = 1;
    int publish_interval = DEFAULT_PUBLISH;
    const char *pi = getenv("BEMFA_PUBLISH");
    if (pi != NULL && pi[0] != '\0') {
        int value = atoi(pi);
        if (value > 0) {
            publish_interval = value;
        } else if (value == 0) {
            publish_enabled = 0;
        }
    }

    /* 1. 解析服务器域名 */
    struct addrinfo hints = {0};
    struct addrinfo *res = NULL;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    int ret = getaddrinfo(BEMFA_HOST, BEMFA_PORT, &hints, &res);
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
    printf("已连接 %s:%s\n", BEMFA_HOST, BEMFA_PORT);

    /* 服务器断开时 send 会触发 SIGPIPE，这里忽略，改为检查返回值 */
    signal(SIGPIPE, SIG_IGN);

    /* 4. 订阅灯光、传感器、蜂鸣器与 RGB 四个主题（一次最多可订阅 8 个主题） */
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "cmd=1&uid=%s&topic=%s\r\n", g_uid, BEMFA_TOPICS);
    if (safe_send(cmd) == -1) {
        perror("send subscribe fail");
        close(tcp_socket);
        return -1;
    }
    printf("已发送订阅: topic=%s\n", BEMFA_TOPICS);

    /* 5. 创建接收线程；未关闭随机发布时再创建发布线程 */
    pthread_t recv_tid, pub_tid;
    ret = pthread_create(&recv_tid, NULL, recv_thread, NULL);
    if (ret != 0) {
        fprintf(stderr, "pthread_create(recv) 失败: %s\n", strerror(ret));
        close(tcp_socket);
        return -1;
    }
    pthread_detach(recv_tid);

    if (publish_enabled) {
        ret = pthread_create(&pub_tid, NULL, publish_thread, &publish_interval);
        if (ret != 0) {
            fprintf(stderr, "pthread_create(publish) 失败: %s\n", strerror(ret));
            close(tcp_socket);
            return -1;
        }
        pthread_detach(pub_tid);
        printf("接收线程与发布线程已启动（传感器发布周期 %d 秒，灯光/蜂鸣器/RGB 由控制端下发）\n", publish_interval);
    } else {
        printf("接收线程已启动（BEMFA_PUBLISH=0，已关闭随机传感器发布）\n");
    }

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
