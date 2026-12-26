// 巴法云与设备配置，与 src/tcp_client.c 保持一致
module.exports = {
  // 用户私钥：可在此填写，或在页面内输入后保存到本机缓存（不进仓库）
  BEMFA_UID: '',
  // 传感器主题（对应 BEMFA_SENSOR_TOPIC）
  SENSOR_TOPIC: 'dht004',
  // 灯光控制主题（对应 BEMFA_LED_TOPIC）
  LED_TOPIC: 'led002',
  // 蜂鸣器主题（对应巴法云控制台 ring）
  BUZZER_TOPIC: 'ring',
  // RGB 灯主题（对应巴法云控制台 rgb）
  RGB_TOPIC: 'rgb',
  // 光敏传感器主题（6 号节点，网关发布 on#<lux>）
  LUX_TOPIC: 'lux006',
  // 直流电机主题（8 号节点，网关转发 on/off 并回执 ack#on/off）
  MOTOR_TOPIC: 'motor008',
  // RGB 预设颜色（设备详情页与联动动作共用），下发 6 位十六进制字符串（不带 #，如 ff0000）
  RGB_COLORS: [
    { name: '红', hex: 'ff0000' },
    { name: '橙', hex: 'ff8800' },
    { name: '黄', hex: 'ffff00' },
    { name: '绿', hex: '00ff00' },
    { name: '青', hex: '00ffff' },
    { name: '蓝', hex: '0000ff' },
    { name: '紫', hex: 'ff00ff' },
    { name: '白', hex: 'ffffff' }
  ],
  // 协议类型：1=MQTT，3=TCP（当前 C 客户端走 TCP）
  BEMFA_TYPE: 3,
  // 自动轮询间隔（毫秒）
  POLL_INTERVAL: 3000,
  // 最近消息距今超过该时间视为离线（毫秒）
  ONLINE_TIMEOUT: 60000
};
