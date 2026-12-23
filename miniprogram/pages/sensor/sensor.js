const config = require('../../config');
const bemfa = require('../../utils/bemfa');
const device = require('../../utils/device');
const nav = require('../../utils/nav');
const themeLib = require('../../utils/theme');

const UID_STORAGE_KEY = 'bemfa_uid';

Page({
  data: {
    theme: 'light',
    uid: '',
    needUid: false,
    name: '温湿度传感器',
    nameDraft: '温湿度传感器',
    topic: config.SENSOR_TOPIC,
    pollInterval: config.POLL_INTERVAL / 1000,
    online: false,
    onlineLabel: '未知',
    onlineTone: 'idle',
    temperature: '--',
    humidity: '--',
    updateTime: '--',
    errorMsg: '',
    loaded: false,
    refreshing: false,
    polling: false,
    statusBarHeight: 20,
    navHeight: 44,
    navRight: 104
  },

  onLoad(options) {
    this.setData(nav.getNavMetrics());
    this.syncTheme();
    const topic = options && options.topic ? decodeURIComponent(options.topic) : config.SENSOR_TOPIC;
    this.setData({ topic });
    this.syncName();
    const saved = wx.getStorageSync(UID_STORAGE_KEY) || '';
    const uid = config.BEMFA_UID || saved;
    this.setData({ uid, needUid: !uid });
  },

  onShow() {
    this.syncTheme();
    this.syncName();
    if (this.data.uid && !this.timer) {
      this.startPolling();
    }
  },

  onHide() {
    this.stopPolling();
  },

  onUnload() {
    this.stopPolling();
  },

  onPullDownRefresh() {
    this.refresh(true).finally(() => wx.stopPullDownRefresh());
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

  syncName() {
    const name = device.resolveTopicName(this.data.topic, '', '温湿度传感器');
    this.setData({ name, nameDraft: name });
  },

  goBack() {
    const pages = getCurrentPages();
    if (pages.length > 1) {
      wx.navigateBack({ delta: 1 });
    } else {
      wx.reLaunch({ url: '/pages/index/index' });
    }
  },

  goHome() {
    wx.reLaunch({ url: '/pages/index/index' });
  },

  startPolling() {
    this.stopPolling();
    this.refresh();
    this.timer = setInterval(() => this.refresh(), config.POLL_INTERVAL);
  },

  stopPolling() {
    if (this.timer) {
      clearInterval(this.timer);
      this.timer = null;
    }
  },

  manualRefresh() {
    if (!this.data.uid) {
      return;
    }
    this.refresh(true);
  },

  refresh(manual) {
    const { uid } = this.data;
    if (!uid || this.data.polling) {
      return Promise.resolve();
    }
    this.setData({ polling: true, refreshing: !!manual });
    const { BEMFA_TYPE, ONLINE_TIMEOUT } = config;
    return bemfa.getLatestMessage(uid, this.data.topic, BEMFA_TYPE)
      .then((sensorMsg) => {
        if (this.data.uid !== uid) {
          return;
        }
        const patch = { polling: false, refreshing: false, loaded: true, errorMsg: '' };
        if (sensorMsg) {
          const parsed = device.parseSensor(sensorMsg.msg);
          if (parsed) {
            patch.temperature = parsed.temperature;
            patch.humidity = parsed.humidity;
          }
          const online = device.isFresh(sensorMsg.unix, ONLINE_TIMEOUT);
          patch.online = online;
          patch.onlineLabel = online ? '在线' : '离线';
          patch.onlineTone = online ? 'ok' : 'warn';
          patch.updateTime = sensorMsg.time || '--';
        } else {
          patch.online = false;
          patch.onlineLabel = '未知';
          patch.onlineTone = 'idle';
          patch.temperature = '--';
          patch.humidity = '--';
          patch.updateTime = '--';
        }
        this.setData(patch);
      })
      .catch((err) => {
        if (this.data.uid !== uid) {
          return;
        }
        this.setData({
          polling: false,
          refreshing: false,
          loaded: true,
          errorMsg: (err && err.message) || '请求失败'
        });
      });
  },

  onNameInput(e) {
    this.setData({ nameDraft: e.detail.value });
  },

  saveName() {
    const text = (this.data.nameDraft || '').trim();
    if (!text) {
      wx.showToast({ title: '名称不能为空', icon: 'none' });
      return;
    }
    const { uid, topic } = this.data;
    const name = device.saveTopicName(topic, text, '温湿度传感器');
    this.setData({ name, nameDraft: name });
    if (uid && topic) {
      bemfa.modifyName(uid, topic, config.BEMFA_TYPE, name).catch(() => {});
    }
    wx.showToast({ title: '名称已保存', icon: 'success' });
  }
});
