#ifndef TOUCH_H
#define TOUCH_H

#define TOUCH_PATH "/dev/input/event0"

int touch_open(const char *path);
void touch_close(void);

/*
 * 等待一次点击（按下后抬起），超时 timeout_ms 返回 0。
 * 返回 1 表示捕获到点击，*x / *y 为已换算到 800x480 屏幕坐标的落点。
 */
int touch_wait_click(int timeout_ms, int *x, int *y);

#endif
