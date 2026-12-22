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

#define BEMFA_HOST         "tcp.bemfa.com"
#define BEMFA_PORT         "8344"
#define BEMFA_TOPICS       "led002,dht004"
#define DEFAULT_HEARTBEAT  60

static int tcp_socket = -1;

/* 打印服务器消息时脱敏 uid，避免私钥进入日志 */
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

    /* 心跳间隔，默认 60 秒；可用 BEMFA_HEARTBEAT 覆盖 */
    int heartbeat = DEFAULT_HEARTBEAT;
    const char *hb = getenv("BEMFA_HEARTBEAT");
    if (hb != NULL && atoi(hb) > 0) {
        heartbeat = atoi(hb);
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

    /* 4. 订阅两个主题（一次最多可订阅 8 个主题） */
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "cmd=1&uid=%s&topic=%s\r\n", uid, BEMFA_TOPICS);
    if (send(tcp_socket, cmd, strlen(cmd), 0) == -1) {
        perror("send subscribe fail");
        close(tcp_socket);
        return -1;
    }
    printf("已发送订阅: topic=%s\n", BEMFA_TOPICS);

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
