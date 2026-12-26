/**
 * @file    config.h
 * @brief   巴法云 TCP 设备云接入参数及上报间隔。
 *
 * @note    热点和服务器参数由 WiFiConfig 写入 HLK-RM04。
 * @warning 私钥会写入固件，分发源码前须清空 LAB_UID，勿公开编译产物。
 */

/* 巴法云私钥，对应发布指令的 uid 字段。 */
#define LAB_UID        "YOUR_BEMFA_UID"

/* 温湿度主题名，须与 TCP 设备云中创建的主题一致。 */
#define LAB_TOPIC      "dht004"

/* 每轮上报后的延时，单位为秒，取值范围为 5 至 30。 */
#define REPORT_SECONDS 10

/* 上报间隔的编译期检查。 */
#if REPORT_SECONDS < 5 || REPORT_SECONDS > 30
#error REPORT_SECONDS must be between 5 and 30
#endif

/* 私钥或主题为空时，负数组长度会触发编译错误。 */
typedef char Fill_in_LAB_UID[(sizeof(LAB_UID)>1)?1:0];
typedef char Fill_in_LAB_TOPIC[(sizeof(LAB_TOPIC)>1)?1:0];