const config = require('../../config');
const bemfa = require('../../utils/bemfa');
const device = require('../../utils/device');
const nav = require('../../utils/nav');
const themeLib = require('../../utils/theme');

const UID_STORAGE_KEY = 'bemfa_uid';

function pad2(value) {
  return value < 10 ? '0' + value : '' + value;
}

function messageText(raw) {
  if (typeof raw === 'string') {
    return raw;
  }
  if (raw == null) {
    return '';
  }
  if (typeof raw === 'object') {
    try {
      return JSON.stringify(raw);
    } catch (e) {
      return '';
    }
  }
  return String(raw);
}

Page({
  data: {
    theme: 'light',
    pageName: 'info',
    uid: '',
    needUid: false,
    devices: [],
    deviceCount: 0,
    syncTime: '--',
    syncError: '',
    loading: false,
    refreshing: false,
    sensorTopic: config.SENSOR_TOPIC,
    ledTopic: config.LED_TOPIC,
    pollInterval: config.POLL_INTERVAL / 1000,
    statusBarHeight: 20,
    navHeight: 44,
    navRight: 104
  },

  onLoad() {
    this.setData(nav.getNavMetrics());
    this.syncTheme();
    const saved = wx.getStorageSync(UID_STORAGE_KEY) || '';
    const uid = config.BEMFA_UID || saved;
    this.setData({ uid, needUid: !uid });
  },

  onShow() {
    this.syncTheme();
    if (this.data.uid) {
      this.loadDevices();
    }
  },

  onPullDownRefresh() {
    this.loadDevices(true).finally(() => wx.stopPullDownRefresh());
  },

  syncTheme() {
    const theme = themeLib.getTheme();
    themeLib.applySystemTheme(theme);
    if (this.data.theme !== theme) {
      this.setData({ theme });
    }
  },

  toggleTheme() {
    const theme = themeLib.setTheme(this.data.theme === 'dark' ? 'light' : 'dark');
    themeLib.applySystemTheme(theme);
    this.setData({ theme });
  },

  switchToDevices() {
    wx.redirectTo({
      url: '/pages/index/index',
      fail: () => wx.reLaunch({ url: '/pages/index/index' })
    });
  },

  switchToInfo() {},

  manualRefresh() {
    if (!this.data.uid) {
      return;
    }
    this.loadDevices(true);
  },

  loadDevices(manual) {
    const { uid } = this.data;
    if (!uid) {
      return Promise.resolve();
    }
    this.setData({ loading: true, refreshing: !!manual, syncError: '' });
    const { BEMFA_TYPE } = config;
    return bemfa.getAllTopics(uid, BEMFA_TYPE)
      .then((list) => {
        if (this.data.uid !== uid) {
          return;
        }
        const rawList = Array.isArray(list) ? list : [];
        const names = {};
        const normalized = [];
        rawList.forEach((raw) => {
          const topic = String((raw && raw.topic) || '').trim();
          if (!topic) {
            return;
          }
          const name = raw.name ? String(raw.name) : '';
          if (name) {
            names[topic] = name;
          }
          normalized.push({
            topic,
            name,
            msg: messageText(raw.msg).trim(),
            online: !!raw.online,
            deviceType: raw.deviceType || raw.tid || '',
            tid: raw.tid || raw.deviceType || ''
          });
        });
        device.cacheCloudTopicNames(names);
        const devices = normalized.map((item) => {
          const role = device.classifyDevice(item.topic, item);
          let fallbackName = item.topic;
          let typeLabel = device.getDeviceTypeLabel(item) || '设备';
          if (role === 'sensor') {
            fallbackName = '温湿度传感器';
            typeLabel = '传感器';
          } else if (role === 'light') {
            fallbackName = '照明灯光';
            typeLabel = '灯光';
          } else if (role === 'buzzer') {
            fallbackName = '蜂鸣器';
            typeLabel = '蜂鸣器';
          } else if (role === 'rgb') {
            fallbackName = 'RGB 灯';
            typeLabel = 'RGB 灯';
          }
          return {
            topic: item.topic,
            name: device.resolveTopicName(item.topic, item.name, fallbackName),
            typeLabel,
            onlineLabel: item.online ? '在线' : '离线',
            onlineTone: item.online ? 'ok' : 'idle'
          };
        });
        const now = new Date();
        this.setData({
          devices,
          deviceCount: devices.length,
          syncTime: pad2(now.getHours()) + ':' + pad2(now.getMinutes()) + ':' + pad2(now.getSeconds()),
          loading: false,
          refreshing: false,
          syncError: ''
        });
      })
      .catch((err) => {
        if (this.data.uid !== uid) {
          return;
        }
        this.setData({
          loading: false,
          refreshing: false,
          syncError: (err && err.message) || '云端同步失败'
        });
      });
  },

  clearUid() {
    wx.showModal({
      title: '更换连接私钥',
      content: '将清除本机保存的 UID 并返回设备页重新配置，确定继续吗？',
      confirmText: '继续',
      success: (res) => {
        if (!res.confirm) {
          return;
        }
        wx.removeStorageSync(UID_STORAGE_KEY);
        wx.reLaunch({ url: '/pages/index/index' });
      }
    });
  }
});
