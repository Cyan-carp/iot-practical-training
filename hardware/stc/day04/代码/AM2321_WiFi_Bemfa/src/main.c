/**
 * @file    main.c
 * @brief   11 号节点 AM2321 温湿度采集与巴法云 TCP 上报。
 *
 * @details STC12C5A16S2，外部晶振 11.0592 MHz。AM2321 的 SDA 接 P1.1。
 *          S1 置于中档时，UART1 与 HLK-RM04 相连，串口格式为 9600 bps、8N1。
 * @note    采用巴法云文本协议，仅发送上报指令，不解析服务器回执。
 * @warning 串口报文包含私钥，调试日志须脱敏。
 * @see     飞瑞敖《物联网综合实验箱实验指导书》实验 8、AM2321 产品手册（单总线时序）。
 */

#include <REG51.H>
#include "config.h"

/* 补充 REG51.H 未定义的 STC 专用寄存器。 */
sfr AUXR = 0x8E;                    /* 辅助寄存器 */
sfr BRT  = 0x9C;                    /* 独立波特率发生器 */

typedef unsigned char u8;           /* Keil C51：8 位无符号整数 */
typedef unsigned int  u16;          /* Keil C51：16 位无符号整数 */

sbit sensorPin = P1^1;              /* AM2321 单总线，数据线接 P1.1 */
u8 sample[5];                       /* 湿度和温度各占两字节，高字节在前，末字节为校验和 */

#define SIGN_BIT        0x8000      /* 温度的最高位为 1 表示负温 */
#define VALUE_BITS      0x7FFF      /* 去掉符号位，保留温度大小 */
#define ONE_THRESHOLD   43          /* 高电平判决阈值，43 个计数约为 47 us */
#define EDGE_TIMEOUT    120         /* 单次电平等待上限，120 个计数约为 130 us */

/**
 * @brief 通过 UART1 阻塞发送一个字节。
 * @param value 待发送的字节。
 * @note  TI 仅反映本地串口发送状态。
 */
void sendByte(u8 value)
{
    TI = 0;
    SBUF = value;
    while (!TI)
    {
        /* 轮询发送标志 TI。 */
    }
}

/**
 * @brief 发送程序存储器中的字符串，不发送结束符。
 * @param text 指向以空字符结尾的 CODE 区字符串。
 */
void sendText(char code *text)
{
    while (*text != 0)
    {
        sendByte(*text++);
    }
}

/**
 * @brief 通过串口输出带一位小数的十进制数。
 * @param value 去除符号位后的测量值，单位为 0.1 摄氏度或 0.1%RH。
 * @note  整数部分由商确定，小数位取除以 10 的余数。例如 229 对应 22.9。
 */
void sendTenths(u16 value)
{
    if (value >= 1000)
    {
        sendByte('0' + value / 1000);
    }
    if (value >= 100)
    {
        sendByte('0' + value / 100 % 10);
    }
    sendByte('0' + value / 10 % 10);
    sendByte('.');
    sendByte('0' + value % 10);
}

/**
 * @brief 使用定时器 0 产生阻塞延时，返回时停止计数。
 * @param ticks 定时器计数次数。16 位模式下传入 0 对应完整的 65536 个计数。
 */
void waitTicks(u16 ticks)
{
    TR0 = 0;
    TF0 = 0;
    ticks = 0 - ticks;             /* 16 位计数器初值为 (65536 - ticks) 的低 16 位 */
    TH0 = ticks >> 8;
    TL0 = (u8)ticks;
    TR0 = 1;

    while (!TF0)
    {
        /* TF0 置位表示定时器溢出。 */
    }
    TR0 = 0;
}

/**
 * @brief 按秒延时。
 * @param seconds 延时秒数。
 * @note  12T 模式下计数频率为 921600 Hz，每 46080 次计数为 50 ms。
 */
void delaySeconds(u8 seconds)
{
    u8 part;

    while (seconds--)
    {
        for (part = 0; part < 20; part++)
        {
            waitTicks(46080);
        }
    }
}

/**
 * @brief 读取 AM2321 单总线数据帧并校验。
 * @retval 1 校验通过，sample 中保存本次采集结果。
 * @retval 0 等待电平跳变超时或校验失败，sample 内容无效。
 * @note  定时器 0 用于测量脉宽，轮询期间的额外延时会影响位判决。
 */
u8 readSensor(void)
{
    u8 byteIndex;
    u8 bitIndex;
    u8 current;

    /* 起始信号：P1.1 拉低约 3 ms，写 1 释放总线。 */
    sensorPin = 0;
    waitTicks(2765);
    sensorPin = 1;

    /* 应答时序为低电平、高电平各约 80 us。每次跳变后重新计时。 */
    TH0 = 0;
    TL0 = 0;
    TR0 = 1;
    while (sensorPin)
    {
        if (TL0 > EDGE_TIMEOUT)
        {
            return 0;
        }
    }

    TL0 = 0;
    while (!sensorPin)
    {
        if (TL0 > EDGE_TIMEOUT)
        {
            return 0;
        }
    }

    TL0 = 0;
    while (sensorPin)
    {
        if (TL0 > EDGE_TIMEOUT)
        {
            return 0;
        }
    }

    /* 按高位在前的顺序接收 5 个字节。 */
    for (byteIndex = 0; byteIndex < 5; byteIndex++)
    {
        current = 0;
        for (bitIndex = 0; bitIndex < 8; bitIndex++)
        {
            /* 每位以约 50 us 的低电平开始，上升沿为脉宽测量起点。 */
            TL0 = 0;
            while (!sensorPin)
            {
                if (TL0 > EDGE_TIMEOUT)
                {
                    return 0;
                }
            }

            /* 高电平典型宽度为 26 至 28 us（位 0）或 70 us（位 1）。 */
            TL0 = 0;
            while (sensorPin)
            {
                if (TL0 > EDGE_TIMEOUT)
                {
                    return 0;
                }
            }

            /* 已接收的位左移，最低位写入本次脉宽判决结果。 */
            current = (current << 1) | (TL0 > ONE_THRESHOLD);
        }
        sample[byteIndex] = current;
    }
    TR0 = 0;

    /* 转换为 u8 保留累加和的低 8 位，与第 5 字节比较。 */
    return (u8)(sample[0] + sample[1] + sample[2] + sample[3]) == sample[4];
}

/**
 * @brief 初始化定时器和 UART1，循环采集温湿度并发送 TCP 上报指令。
 * @note  读取失败或数据超出程序限定范围时，跳过本轮发送。
 */
void main(void)
{
    u16 humidity10;                 /* 相对湿度，单位 0.1%RH */
    u16 temperature10;              /* 温度，单位 0.1 摄氏度，最高位为符号位 */

    EA = 0;                         /* 关闭中断，避免中断延时影响脉宽测量 */
    sensorPin = 1;
    TMOD = 1;                       /* 定时器 0，模式 1 */
    AUXR &= 0x7F;                   /* 定时器 0 使用 12T */

    /* UART1 使用独立波特率发生器，9600 bps，8N1。 */
    PCON |= 0x80;                   /* SMOD = 1，波特率加倍 */
    SCON = 0x40;                    /* 串口方式 1，关闭接收 */
    AUXR |= 0x05;                   /* UART1 选择独立波特率发生器，使用 1T 时钟 */
    BRT = 184;                      /* 256 - 11059200 / (16 * 9600) */
    AUXR |= 0x10;                   /* 启动独立波特率发生器 */

    delaySeconds(3);                /* 预留 AM2321 上电稳定时间 */
    while (1)
    {
        if (readSensor())
        {
            /* 先扩展至 16 位再合并高低字节，温度符号位保留至报文封装。 */
            humidity10 = ((u16)sample[0] << 8) | sample[1];
            temperature10 = ((u16)sample[2] << 8) | sample[3];

            /* 上报前检查湿度不超过 100.0%RH，温度绝对值不超过 80.0 摄氏度。 */
            if (humidity10 <= 1000 && (temperature10 & VALUE_BITS) <= 800)
            {
                /* 发布指令的 msg 字段为 on#温度#湿度，温度符号单独发送。 */
                sendText("cmd=2&uid=" LAB_UID "&topic=" LAB_TOPIC "&msg=on#");
                if (temperature10 & SIGN_BIT)
                {
                    sendByte('-');
                }
                sendTenths(temperature10 & VALUE_BITS);
                sendText("#");
                sendTenths(humidity10);
                sendText("\r\n");  /* 以 CRLF 结束一条发布指令 */
            }
        }

        /* 每轮均执行延时，实际周期还包括采集和串口发送时间。 */
        delaySeconds(REPORT_SECONDS);
    }
}