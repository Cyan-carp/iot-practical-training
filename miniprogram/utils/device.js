// 设备消息解析、在线判断、类型识别与按主题保存的名称

const config = require('../config');

const TOPIC_NAMES_STORAGE_KEY = 'topic_names';
const CLOUD_NAMES_STORAGE_KEY = 'cloud_topic_names';
const NAME_MAX_LENGTH = 12;

const ROLE_TITLES = {
  sensor: '温湿度',
  lux: '光照度',
  motor: '直流电机',
  light: '灯光状态',
  buzzer: '蜂鸣器',
  rgb: 'RGB 灯',
  other: '设备'
};

const ROLE_DEFAULT_NAMES = {
  sensor: '温湿度传感器',
  lux: '光敏传感器',
  motor: '直流电机',
  light: '照明灯光',
  buzzer: '蜂鸣器',
  rgb: 'RGB 灯',
  other: '设备'
};

const TYPE_LABELS = {
  outlet: '插座',
  light: '灯',
  fan: '风扇',
  sensor: '传感器',
  aircondition: '空调',
  switch: '开关',
  curtain: '窗帘',
  thermostat: '温控器',
  waterheater: '热水器',
  television: '电视',
  airpurifier: '空气净化器'
};

// 解析开关类消息（on/off），无法识别返回 null
function normalizeSwitch(raw) {
  if (typeof raw !== 'string') {
    return null;
  }
  const state = raw.trim().toLowerCase();
  if (state === 'on' || state === 'off') {
    return state;
  }
  return null;
}

// 解析 RGB 消息：on、off 或 6 位十六进制颜色（可带 #），无法识别返回 null
function normalizeRgb(raw) {
  if (typeof raw !== 'string') {
    return null;
  }
  const value = raw.trim().toLowerCase();
  if (value === 'on') {
    return { on: true, hex: '' };
  }
  if (value === 'off') {
    return { on: false, hex: '' };
  }
  const match = /^#?([0-9a-f]{6})$/.exec(value);
  if (!match) {
    return null;
  }
  return { on: true, hex: match[1] };
}

// 颜色消息统一为 6 位小写十六进制（不带 #）
function rgbHexMessage(hex) {
  return String(hex || '')
    .trim()
    .toLowerCase()
    .replace(/^#/, '');
}

// 解析 tcp_client.c 发布格式：on#23.500000#56（状态#温度#湿度）
function parseSensor(raw) {
  if (typeof raw !== 'string') {
    return null;
  }
  const parts = raw.trim().split('#');
  if (parts.length !== 3 || !/^(on|off)$/i.test(parts[0].trim()) ||
      !parts.slice(1).every(v => /^-?[0-9]+([.][0-9]+)?$/.test(v.trim()))) {
    return null;
  }
  const temperature = Number(parts[1]);
  const humidity = Number(parts[2]);
  if (!isFinite(temperature) || !isFinite(humidity) || humidity < 0 || humidity > 100 || temperature < -50 || temperature > 125) {
    return null;
  }
  return {
    status: parts[0].trim(),
    temperature: temperature.toFixed(1),
    humidity: String(Math.round(humidity))
  };
}

// 解析网关光敏消息：on#543 或裸数字 543，返回 { status, lux }
function parseLux(raw) {
  if (typeof raw !== 'string') {
    return null;
  }
  const text = raw.trim();
  let status = 'on';
  let value = text;
  if (text.indexOf('#') >= 0) {
    const parts = text.split('#');
    if (parts.length !== 2 || !/^(on|off)$/i.test(parts[0].trim())) {
      return null;
    }
    status = parts[0].trim().toLowerCase();
    value = parts[1].trim();
  }
  if (!/^[0-9]+$/.test(value)) {
    return null;
  }
  const lux = Number(value);
  if (!isFinite(lux) || lux < 0 || lux > 65535) {
    return null;
  }
  return { status, lux: String(lux) };
}

// 仅判断数据时效，在线状态由主题单独提供
function isFresh(unix, timeout) {
  const ts = (unix || 0) * 1000;
  return ts > 0 && ts <= Date.now() + 5000 && Date.now() - ts <= timeout;
}

function normalizeName(raw, fallback) {
  const text = String(raw == null ? '' : raw).replace(/\s+/g, ' ').trim();
  if (!text) {
    return fallback;
  }
  return text.length > NAME_MAX_LENGTH ? text.slice(0, NAME_MAX_LENGTH) : text;
}

function getTopicNameOverrides() {
  let saved = {};
  try {
    saved = wx.getStorageSync(TOPIC_NAMES_STORAGE_KEY) || {};
  } catch (e) {
    saved = {};
  }
  if (!saved || typeof saved !== 'object') {
    saved = {};
  }
  return saved;
}

function getCloudTopicNames() {
  let saved = {};
  try {
    saved = wx.getStorageSync(CLOUD_NAMES_STORAGE_KEY) || {};
  } catch (e) {
    saved = {};
  }
  if (!saved || typeof saved !== 'object') {
    saved = {};
  }
  return saved;
}

// 缓存云端主题昵称（allTopic.name），供详情页与离线展示使用
function cacheCloudTopicNames(map) {
  const next = {};
  if (map && typeof map === 'object') {
    Object.keys(map).forEach((topic) => {
      const name = normalizeName(map[topic], '');
      if (topic && name) {
        next[topic] = name;
      }
    });
  }
  try {
    wx.setStorageSync(CLOUD_NAMES_STORAGE_KEY, next);
  } catch (e) {
    // 写缓存失败不影响页面数据
  }
  return next;
}

// 名称优先级：本机自定义名称 > 云端主题昵称 > 角色默认名称 > 主题
function resolveTopicName(topic, cloudName, fallback) {
  const key = String(topic || '');
  if (!key) {
    return fallback || '';
  }
  const overrides = getTopicNameOverrides();
  if (overrides[key]) {
    return normalizeName(overrides[key], fallback || key);
  }
  const cloud = normalizeName(cloudName, '') || normalizeName(getCloudTopicNames()[key], '');
  if (cloud) {
    return cloud;
  }
  return fallback || key;
}

// 保存本机自定义名称（按主题存储，最长 12 字）
function saveTopicName(topic, raw, fallback) {
  const key = String(topic || '');
  if (!key) {
    return fallback || '';
  }
  const overrides = getTopicNameOverrides();
  overrides[key] = normalizeName(raw, fallback || key);
  try {
    wx.setStorageSync(TOPIC_NAMES_STORAGE_KEY, overrides);
  } catch (e) {
    // 写入失败时仍返回内存中的结果
  }
  return overrides[key];
}

// 按主题名称与云端类型识别设备角色
function classifyDevice(topic, meta) {
  const key = String(topic || '');
  const item = meta || {};
  const tid = String(item.deviceType || item.tid || '').toLowerCase();
  const text = (key + ' ' + String(item.name || '') + ' ' + tid).toLowerCase();
  if (key && key === config.SENSOR_TOPIC) return 'sensor';
  if (key && key === config.LED_TOPIC) return 'light';
  if (key && key === config.BUZZER_TOPIC) return 'buzzer';
  if (key && key === config.RGB_TOPIC) {
    return 'rgb';
  }
  if (key && key === config.LUX_TOPIC) return 'lux';
  if (key && key === config.MOTOR_TOPIC) return 'motor';
  if (/rgb|color|彩|灯带|氛围/.test(text)) {
    return 'rgb';
  }
  if (/buzz|beep|alarm|蜂鸣|警报|报警/.test(text)) {
    return 'buzzer';
  }
  if (/lux|光敏|光照|照度|illumin/.test(text)) {
    return 'lux';
  }
  if (/motor|电机/.test(text)) {
    return 'motor';
  }
  if (tid === 'sensor' || /dht|temp|humid|sensor|温湿度|传感器/.test(text) || /004$/.test(key)) {
    return 'sensor';
  }
  if (tid === 'light' || /led|light|lamp|灯/.test(text) || /002$/.test(key)) {
    return 'light';
  }
  return 'other';
}

function getRoleTitle(role) {
  return ROLE_TITLES[role] || ROLE_TITLES.other;
}

function getRoleDefaultName(role) {
  return ROLE_DEFAULT_NAMES[role] || ROLE_DEFAULT_NAMES.other;
}

function getDeviceTypeLabel(meta) {
  const item = meta || {};
  const tid = String(item.deviceType || item.tid || '').toLowerCase();
  return TYPE_LABELS[tid] || '';
}

module.exports = {
  normalizeSwitch,
  normalizeRgb,
  rgbHexMessage,
  parseSensor,
  parseLux,
  isFresh,
  classifyDevice,
  getRoleTitle,
  getRoleDefaultName,
  getDeviceTypeLabel,
  resolveTopicName,
  saveTopicName,
  cacheCloudTopicNames
};
