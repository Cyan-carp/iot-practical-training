#include "touch.h"
#include "gfx.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <unistd.h>

static int ts_fd = -1;
static int last_x = 0;
static int last_y = 0;
static int have_x = 0;
static int have_y = 0;
static int abs_x_min = 0;
static int abs_x_max = SCREEN_W - 1;
static int abs_y_min = 0;
static int abs_y_max = SCREEN_H - 1;

static int map_axis(int value, int min, int max, int size)
{
    if (max <= min) {
        return 0;
    }
    long scaled = (long)(value - min) * size / (max - min);
    if (scaled < 0) {
        scaled = 0;
    }
    if (scaled >= size) {
        scaled = size - 1;
    }
    return (int)scaled;
}

int touch_open(const char *path)
{
    ts_fd = open(path, O_RDONLY | O_NONBLOCK);
    if (ts_fd < 0) {
        perror("open touchscreen");
        return -1;
    }

    /*
     * 用 EVIOCGABS 读取驱动上报的真实坐标范围，再线性映射到 800x480。
     * 不能写死 1024x600：本板 ft5x0x 上报范围就是 0..800 / 0..480，
     * 固定缩放会把落点整体压小，导致点到右下卡片却命中右上卡片。
     */
    struct input_absinfo ai;
    if (ioctl(ts_fd, EVIOCGABS(ABS_X), &ai) == 0 && ai.maximum > ai.minimum) {
        abs_x_min = ai.minimum;
        abs_x_max = ai.maximum;
    }
    if (ioctl(ts_fd, EVIOCGABS(ABS_Y), &ai) == 0 && ai.maximum > ai.minimum) {
        abs_y_min = ai.minimum;
        abs_y_max = ai.maximum;
    }
    printf("[touch] 范围 X=%d..%d Y=%d..%d -> %dx%d\n",
           abs_x_min, abs_x_max, abs_y_min, abs_y_max, SCREEN_W, SCREEN_H);
    fflush(stdout);
    return 0;
}

void touch_close(void)
{
    if (ts_fd >= 0) {
        close(ts_fd);
        ts_fd = -1;
    }
}

int touch_wait_click(int timeout_ms, int *x, int *y)
{
    if (ts_fd < 0) {
        return 0;
    }

    fd_set rfds;
    FD_ZERO(&rfds);
    FD_SET(ts_fd, &rfds);
    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    int r = select(ts_fd + 1, &rfds, NULL, NULL, &tv);
    if (r <= 0) {
        return 0;
    }

    int clicked = 0;
    int click_x = 0;
    int click_y = 0;
    struct input_event ev;

    while (read(ts_fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
        if (ev.type == EV_ABS) {
            if (ev.code == ABS_X) {
                last_x = map_axis(ev.value, abs_x_min, abs_x_max, SCREEN_W);
                have_x = 1;
            } else if (ev.code == ABS_Y) {
                last_y = map_axis(ev.value, abs_y_min, abs_y_max, SCREEN_H);
                have_y = 1;
            }
        } else if (ev.type == EV_KEY && ev.code == BTN_TOUCH) {
            if (ev.value == 0 && have_x && have_y) {
                /* 抬起时记为一次点击；忽略按住过程中的移动 */
                if (!clicked) {
                    clicked = 1;
                    click_x = last_x;
                    click_y = last_y;
                }
            }
        }
    }

    if (clicked) {
        *x = click_x;
        *y = click_y;
        return 1;
    }
    return 0;
}
