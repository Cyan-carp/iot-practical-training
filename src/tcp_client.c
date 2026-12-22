#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/select.h>
#include <sys/time.h>

#define BEMFA_HOST         "tcp.bemfa.com"
#define BEMFA_PORT         "8344"
#define BEMFA_TOPICS       "led002,dht004"
#define DEFAULT_HEARTBEAT  60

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
    int tcp_socket = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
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

    /* 5. 循环接收消息，并定时发送心跳保活 */
    time_t last_ping = time(NULL);
    char buf[1024];

    while (1) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(tcp_socket, &readfds);
        struct timeval tv = {1, 0};   /* 每 1 秒检查一次是否该发心跳 */

        int nready = select(tcp_socket + 1, &readfds, NULL, NULL, &tv);
        if (nready > 0) {
            ssize_t n = recv(tcp_socket, buf, sizeof(buf) - 1, 0);
            if (n <= 0) {
                printf("服务器断开连接\n");
                break;
            }
            buf[n] = '\0';
            printf("收到消息: %s\n", buf);
        } else if (nready == 0) {
            if (time(NULL) - last_ping >= heartbeat) {
                if (send(tcp_socket, "ping\r\n", 6, 0) == -1) {
                    perror("send heartbeat fail");
                    break;
                }
                last_ping = time(NULL);
                printf("已发送心跳 ping\n");
            }
        } else {
            if (errno == EINTR) {
                continue;
            }
            perror("select fail");
            break;
        }
    }

    close(tcp_socket);
    return 0;
}
