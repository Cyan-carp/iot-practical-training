#ifndef BEMFA_H
#define BEMFA_H

#include <pthread.h>
#include <stdint.h>

#define DEV_COUNT 4
#define TOPIC_COUNT 6

enum {
    DEV_LED = 0,
    DEV_RING = 1,
    DEV_RGB = 2,
    DEV_MOTOR = 3
};

enum {
    TOPIC_DHT = 0,
    TOPIC_LUX = 1,
    TOPIC_LED = 2,
    TOPIC_RING = 3,
    TOPIC_RGB = 4,
    TOPIC_MOTOR = 5
};

typedef enum {
    LINK_DISCONNECTED = 0,
    LINK_CONNECTING,
    LINK_CONNECTED
} LinkState;

typedef enum {
    DEV_UNKNOWN = 0,
    DEV_ON,
    DEV_OFF,
    DEV_TIMEOUT
} DevState;

typedef struct {
    DevState state;
    long long state_time;
    char pending[16];          /* 非空表示有等待回执的指令 */
    long long pending_deadline;
} DevCtrl;

typedef struct {
    int has;
    char msg[48];
    long long time;
} TopicInfo;

typedef struct {
    LinkState link;
    long long link_since;
    int reconnect_count;
    char server[64];

    int has_dht;
    float temp;
    float humi;
    long long dht_time;

    int has_lux;
    int lux;
    long long lux_time;

    DevCtrl dev[DEV_COUNT];
    uint32_t rgb_color;
    int rgb_has_color;

    TopicInfo topic[TOPIC_COUNT];
} AppState;

extern pthread_mutex_t g_lock;
extern AppState g_state;
extern const char *const g_topic_names[TOPIC_COUNT];

long long mono_sec(void);
long long mono_ms(void);

int bemfa_start(const char *uid);
void bemfa_snapshot(AppState *out);

/* 下发设备控制指令，成功入队返回 0；未连接或队列满返回 -1 */
int bemfa_command(int dev, const char *msg);

#endif
