#include "bemfa.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#define SUB_TOPICS "led002,dht004,ring,rgb,lux006,motor008"
#define CMD_TIMEOUT_MS 12000
#define HEARTBEAT_SEC 60
#define RECONNECT_DELAY_SEC 3
#define OUTBOX_CAP 16

const char *const g_topic_names[TOPIC_COUNT] = {
    "dht004", "lux006", "led002", "ring", "rgb", "motor008"
};

pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
AppState g_state;

static char g_uid[128];
static char g_host[64] = "tcp.bemfa.com";
static char g_port[16] = "8344";

typedef struct {
    char topic[16];
    char msg[32];
} OutCmd;

static OutCmd outbox[OUTBOX_CAP];
static int outbox_head = 0;
static int outbox_tail = 0;
static int outbox_count = 0;

long long mono_sec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec;
}

long long mono_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void blog(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    fflush(stdout);
}

static int topic_to_dev(int topic)
{
    switch (topic) {
    case TOPIC_LED:
        return DEV_LED;
    case TOPIC_RING:
        return DEV_RING;
    case TOPIC_RGB:
        return DEV_RGB;
    case TOPIC_MOTOR:
        return DEV_MOTOR;
    default:
        return -1;
    }
}

static int extract_field(const char *line, const char *key, char *out, size_t out_size)
{
    const char *p = strstr(line, key);
    if (p == NULL) {
        return 0;
    }
    p += strlen(key);
    size_t i = 0;
    while (*p != '\0' && *p != '&' && *p != '\r' && *p != '\n' && i + 1 < out_size) {
        out[i++] = *p++;
    }
    out[i] = '\0';
    return i > 0;
}

static int hex_value(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

static int parse_hex6(const char *s, uint32_t *out)
{
    if (strlen(s) != 6) {
        return 0;
    }
    uint32_t v = 0;
    for (int i = 0; i < 6; i++) {
        int h = hex_value(s[i]);
        if (h < 0) {
            return 0;
        }
        v = (v << 4) | (uint32_t)h;
    }
    *out = v;
    return 1;
}

static void update_dht(const char *msg)
{
    if (strncmp(msg, "on#", 3) != 0) {
        return;
    }
    float t = 0.0f;
    float h = 0.0f;
    if (sscanf(msg + 3, "%f#%f", &t, &h) != 2) {
        return;
    }
    if (t < -40.0f || t > 125.0f || h < 0.0f || h > 100.0f) {
        return;
    }
    pthread_mutex_lock(&g_lock);
    g_state.has_dht = 1;
    g_state.temp = t;
    g_state.humi = h;
    g_state.dht_time = mono_sec();
    pthread_mutex_unlock(&g_lock);
}

static void update_lux(const char *msg)
{
    const char *p = msg;
    if (strncmp(p, "on#", 3) == 0) {
        p += 3;
    }
    char *end = NULL;
    errno = 0;
    long v = strtol(p, &end, 10);
    if (end == p || errno != 0) {
        return;
    }
    while (*end == ' ' || *end == '\t') {
        end++;
    }
    if (*end != '\0') {
        return;
    }
    if (v < 0 || v > 200000) {
        return;
    }
    pthread_mutex_lock(&g_lock);
    g_state.has_lux = 1;
    g_state.lux = (int)v;
    g_state.lux_time = mono_sec();
    pthread_mutex_unlock(&g_lock);
}

/* 只有设备回执（ack#...）才更新设备状态并清除等待回执标记 */
static void apply_ack(int topic, const char *payload)
{
    int dev = topic_to_dev(topic);
    if (dev < 0) {
        return;
    }
    DevState state = DEV_UNKNOWN;
    int valid = 0;
    uint32_t color = 0;
    int has_color = 0;

    if (strcmp(payload, "on") == 0) {
        state = DEV_ON;
        valid = 1;
    } else if (strcmp(payload, "off") == 0) {
        state = DEV_OFF;
        valid = 1;
    } else if (dev == DEV_RGB && parse_hex6(payload, &color)) {
        state = (color == 0) ? DEV_OFF : DEV_ON;
        valid = 1;
        has_color = 1;
    }
    if (!valid) {
        return;
    }

    pthread_mutex_lock(&g_lock);
    DevCtrl *d = &g_state.dev[dev];
    d->state = state;
    d->state_time = mono_sec();
    d->pending[0] = '\0';
    d->pending_deadline = 0;
    if (has_color) {
        g_state.rgb_color = color;
        g_state.rgb_has_color = 1;
    }
    pthread_mutex_unlock(&g_lock);

    blog("[bemfa] 设备回执 topic=%s ack#%s\n", g_topic_names[topic], payload);
}

static void process_line(const char *line)
{
    while (*line == ' ' || *line == '\t') {
        line++;
    }
    if (*line == '\0') {
        return;
    }
    if (strncmp(line, "cmd=1", 5) == 0) {
        /* 订阅应答（cmd=1&res=...）无需处理 */
        return;
    }

    char topic[32];
    char msg[64];
    if (!extract_field(line, "topic=", topic, sizeof(topic))) {
        return;
    }
    if (!extract_field(line, "msg=", msg, sizeof(msg))) {
        return;
    }

    int ti = -1;
    for (int i = 0; i < TOPIC_COUNT; i++) {
        if (strcmp(topic, g_topic_names[i]) == 0) {
            ti = i;
            break;
        }
    }
    if (ti < 0) {
        return;
    }

    pthread_mutex_lock(&g_lock);
    TopicInfo *info = &g_state.topic[ti];
    info->has = 1;
    strncpy(info->msg, msg, sizeof(info->msg) - 1);
    info->msg[sizeof(info->msg) - 1] = '\0';
    info->time = mono_sec();
    pthread_mutex_unlock(&g_lock);

    if (ti == TOPIC_DHT) {
        update_dht(msg);
    } else if (ti == TOPIC_LUX) {
        update_lux(msg);
    } else if (strncmp(msg, "ack#", 4) == 0) {
        apply_ack(ti, msg + 4);
    }
    /* 非 ack 的控制主题消息是其他控制端指令或己方发布回显，不改设备确认状态 */

    blog("[bemfa] 收到 topic=%s msg=%s\n", topic, msg);
}

static int send_all(int fd, const char *data, size_t len)
{
    size_t off = 0;
    while (off < len) {
        ssize_t n = send(fd, data + off, len - off, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        off += (size_t)n;
    }
    return 0;
}

static int drain_outbox(int fd)
{
    OutCmd items[OUTBOX_CAP];
    int count = 0;

    pthread_mutex_lock(&g_lock);
    while (outbox_count > 0) {
        items[count++] = outbox[outbox_head];
        outbox_head = (outbox_head + 1) % OUTBOX_CAP;
        outbox_count--;
    }
    pthread_mutex_unlock(&g_lock);

    for (int i = 0; i < count; i++) {
        char cmd[256];
        int len = snprintf(cmd, sizeof(cmd), "cmd=2&uid=%s&topic=%s&msg=%s\r\n",
                           g_uid, items[i].topic, items[i].msg);
        if (len <= 0 || (size_t)len >= sizeof(cmd)) {
            continue;
        }
        if (send_all(fd, cmd, (size_t)len) != 0) {
            return -1;
        }
        blog("[bemfa] 已发布 topic=%s msg=%s\n", items[i].topic, items[i].msg);
    }
    return 0;
}

static void expire_pending(void)
{
    static const char *dev_names[DEV_COUNT] = {"灯光", "蜂鸣器", "RGB 灯", "直流电机"};
    char expired[DEV_COUNT][16];
    int n = 0;
    long long now = mono_ms();

    pthread_mutex_lock(&g_lock);
    for (int i = 0; i < DEV_COUNT; i++) {
        DevCtrl *d = &g_state.dev[i];
        if (d->pending[0] != '\0' && now >= d->pending_deadline) {
            d->pending[0] = '\0';
            d->pending_deadline = 0;
            d->state = DEV_TIMEOUT;
            d->state_time = mono_sec();
            strncpy(expired[n], dev_names[i], 15);
            expired[n][15] = '\0';
            n++;
        }
    }
    pthread_mutex_unlock(&g_lock);

    for (int i = 0; i < n; i++) {
        blog("[bemfa] 指令未收到回执: %s\n", expired[i]);
    }
}

static int tcp_connect_server(void)
{
    struct addrinfo hints;
    struct addrinfo *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    int ret = getaddrinfo(g_host, g_port, &hints, &res);
    if (ret != 0 || res == NULL) {
        blog("[bemfa] 域名解析失败: %s (%s)\n", g_host, gai_strerror(ret));
        return -1;
    }

    int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0) {
        freeaddrinfo(res);
        return -1;
    }

    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    int r = connect(fd, res->ai_addr, res->ai_addrlen);
    freeaddrinfo(res);

    if (r < 0 && errno != EINPROGRESS) {
        close(fd);
        return -1;
    }
    if (r < 0) {
        fd_set wfds;
        FD_ZERO(&wfds);
        FD_SET(fd, &wfds);
        struct timeval tv;
        tv.tv_sec = 5;
        tv.tv_usec = 0;
        if (select(fd + 1, NULL, &wfds, NULL, &tv) <= 0) {
            close(fd);
            return -1;
        }
        int err = 0;
        socklen_t len = sizeof(err);
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) < 0 || err != 0) {
            close(fd);
            return -1;
        }
    }
    /* 恢复阻塞模式，后续读写由 select 驱动 */
    fcntl(fd, F_SETFL, flags);
    return fd;
}

static void set_link(LinkState st)
{
    pthread_mutex_lock(&g_lock);
    g_state.link = st;
    if (st == LINK_CONNECTED) {
        g_state.link_since = mono_sec();
    }
    pthread_mutex_unlock(&g_lock);
}

static void *bemfa_thread(void *arg)
{
    (void)arg;
    int fd = -1;
    long long next_connect = 0;
    long long last_hb = 0;
    char line[256];
    int line_len = 0;

    while (1) {
        if (fd < 0) {
            if (mono_sec() < next_connect) {
                usleep(200000);
                continue;
            }
            set_link(LINK_CONNECTING);
            fd = tcp_connect_server();
            if (fd < 0) {
                set_link(LINK_DISCONNECTED);
                pthread_mutex_lock(&g_lock);
                g_state.reconnect_count++;
                pthread_mutex_unlock(&g_lock);
                blog("[bemfa] 连接失败，%d 秒后重试（%s:%s）\n", RECONNECT_DELAY_SEC, g_host, g_port);
                next_connect = mono_sec() + RECONNECT_DELAY_SEC;
                continue;
            }

            char sub[256];
            int len = snprintf(sub, sizeof(sub), "cmd=1&uid=%s&topic=%s\r\n", g_uid, SUB_TOPICS);
            if (len <= 0 || (size_t)len >= sizeof(sub) || send_all(fd, sub, (size_t)len) != 0) {
                blog("[bemfa] 发送订阅失败\n");
                close(fd);
                fd = -1;
                set_link(LINK_DISCONNECTED);
                next_connect = mono_sec() + RECONNECT_DELAY_SEC;
                continue;
            }

            set_link(LINK_CONNECTED);
            last_hb = mono_sec();
            line_len = 0;
            blog("[bemfa] 已连接 %s:%s 并订阅主题 %s\n", g_host, g_port, SUB_TOPICS);
        }

        if (drain_outbox(fd) != 0) {
            close(fd);
            fd = -1;
            set_link(LINK_DISCONNECTED);
            blog("[bemfa] 发送失败，连接断开，%d 秒后重连\n", RECONNECT_DELAY_SEC);
            next_connect = mono_sec() + RECONNECT_DELAY_SEC;
            continue;
        }

        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(fd, &rfds);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 200000;
        int r = select(fd + 1, &rfds, NULL, NULL, &tv);

        if (r > 0 && FD_ISSET(fd, &rfds)) {
            char buf[1024];
            ssize_t n = recv(fd, buf, sizeof(buf), 0);
            if (n <= 0) {
                blog("[bemfa] 连接断开，%d 秒后重连\n", RECONNECT_DELAY_SEC);
                close(fd);
                fd = -1;
                set_link(LINK_DISCONNECTED);
                next_connect = mono_sec() + RECONNECT_DELAY_SEC;
                continue;
            }
            for (ssize_t i = 0; i < n; i++) {
                char c = buf[i];
                if (c == '\n' || c == '\r') {
                    if (line_len > 0) {
                        line[line_len] = '\0';
                        process_line(line);
                        line_len = 0;
                    }
                } else if (line_len < (int)sizeof(line) - 1) {
                    line[line_len++] = c;
                } else {
                    line_len = 0;
                }
            }
        } else if (r < 0 && errno != EINTR) {
            blog("[bemfa] select 错误: %s\n", strerror(errno));
            close(fd);
            fd = -1;
            set_link(LINK_DISCONNECTED);
            next_connect = mono_sec() + RECONNECT_DELAY_SEC;
            continue;
        }

        long long now = mono_sec();
        if (now - last_hb >= HEARTBEAT_SEC) {
            if (send_all(fd, "ping\r\n", 6) != 0) {
                close(fd);
                fd = -1;
                set_link(LINK_DISCONNECTED);
                blog("[bemfa] 心跳发送失败，%d 秒后重连\n", RECONNECT_DELAY_SEC);
                next_connect = now + RECONNECT_DELAY_SEC;
                continue;
            }
            last_hb = now;
            blog("[bemfa] 已发送心跳 ping\n");
        }

        expire_pending();
    }
    return NULL;
}

void bemfa_snapshot(AppState *out)
{
    pthread_mutex_lock(&g_lock);
    *out = g_state;
    pthread_mutex_unlock(&g_lock);
}

int bemfa_command(int dev, const char *msg)
{
    static const int dev_to_topic[DEV_COUNT] = {TOPIC_LED, TOPIC_RING, TOPIC_RGB, TOPIC_MOTOR};
    if (dev < 0 || dev >= DEV_COUNT || msg == NULL || msg[0] == '\0') {
        return -1;
    }
    const char *topic = g_topic_names[dev_to_topic[dev]];

    pthread_mutex_lock(&g_lock);
    if (g_state.link != LINK_CONNECTED || outbox_count >= OUTBOX_CAP) {
        pthread_mutex_unlock(&g_lock);
        return -1;
    }
    DevCtrl *d = &g_state.dev[dev];
    strncpy(d->pending, msg, sizeof(d->pending) - 1);
    d->pending[sizeof(d->pending) - 1] = '\0';
    d->pending_deadline = mono_ms() + CMD_TIMEOUT_MS;

    OutCmd *slot = &outbox[outbox_tail];
    strncpy(slot->topic, topic, sizeof(slot->topic) - 1);
    slot->topic[sizeof(slot->topic) - 1] = '\0';
    strncpy(slot->msg, msg, sizeof(slot->msg) - 1);
    slot->msg[sizeof(slot->msg) - 1] = '\0';
    outbox_tail = (outbox_tail + 1) % OUTBOX_CAP;
    outbox_count++;
    pthread_mutex_unlock(&g_lock);
    return 0;
}

int bemfa_start(const char *uid)
{
    if (uid == NULL || uid[0] == '\0') {
        return -1;
    }
    memset(&g_state, 0, sizeof(g_state));
    g_state.link = LINK_DISCONNECTED;
    g_state.rgb_color = 0xff0000;
    g_state.rgb_has_color = 0;

    strncpy(g_uid, uid, sizeof(g_uid) - 1);
    g_uid[sizeof(g_uid) - 1] = '\0';

    const char *h = getenv("BEMFA_HOST");
    if (h != NULL && h[0] != '\0') {
        snprintf(g_host, sizeof(g_host), "%s", h);
    }
    const char *p = getenv("BEMFA_PORT");
    if (p != NULL && p[0] != '\0') {
        snprintf(g_port, sizeof(g_port), "%s", p);
    }
    snprintf(g_state.server, sizeof(g_state.server), "%s:%s", g_host, g_port);

    signal(SIGPIPE, SIG_IGN);

    pthread_t tid;
    if (pthread_create(&tid, NULL, bemfa_thread, NULL) != 0) {
        perror("pthread_create");
        return -1;
    }
    pthread_detach(tid);
    blog("[bemfa] 客户端已启动，服务器 %s，私钥已配置（已脱敏）\n", g_state.server);
    return 0;
}
