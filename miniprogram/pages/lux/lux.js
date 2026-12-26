const bemfa = require('../../utils/bemfa');
const config = require('../../config');

const device = require('../../utils/device');
const nav = require('../../utils/nav');
const themeLib = require('../../utils/theme');

const UID_STORAGE_KEY = 'bemfa_uid';

const hub = require('../../utils/hub');
const live = require('../../utils/live');
Page(Object.assign({}, live, require('../../utils/trend'), {
  data: {
    theme: 'light', hours: 6, ranges: [1,6,24,168],
    uid: '',
    needUid: false,
    name: '光敏传感器',
    nameDraft: '光敏传感器',
    topic: config.LUX_TOPIC,
    pollInterval: config.POLL_INTERVAL / 1000,
    online: false,
    onlineLabel: '未知',
    onlineTone: 'idle',
    lux: '--',
    luxRange: '--',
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
    const topic = options && options.topic ? decodeURIComponent(options.topic) : config.LUX_TOPIC;
    this.setData({ topic });
    this.syncName();
    const saved = wx.getStorageSync(UID_STORAGE_KEY) || '';
    const uid = config.BEMFA_UID || saved;
    this.setData({ uid, needUid: !uid });
  },

  renderHub({syncError}) {
    const r = hub.find(this.data.topic);
    if (!r) return;
    const value = !r.issue && r.lux;
    this.setData({
      online: r.online,
      onlineLabel: r.onlineLabel,
      onlineTone: r.onlineTone,
      loaded: true,
      updateTime: r.time,
      errorMsg: r.issue || syncError,
      lux: value || '--'
    }, () => this.drawHistory());
  },

  syncTheme() {
    const theme = themeLib.getTheme();
    themeLib.applySystemTheme(theme);
    if (this.data.theme !== theme) {
      this.setData({ theme },()=>this.drawHistory(true));
    }
  },

  toggleTheme() {
    const theme = themeLib.setTheme(this.data.theme === 'dark' ? 'light' : 'dark');
    themeLib.applySystemTheme(theme);
    this.setData({ theme },()=>this.drawHistory(true));
  },

  syncName() {
    const name = device.resolveTopicName(this.data.topic, '', '光敏传感器');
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
    const name = device.saveTopicName(topic, text, '光敏传感器');
    this.setData({ name, nameDraft: name });
    if (uid && topic) {
      bemfa.modifyName(uid, topic, config.BEMFA_TYPE, name).catch(() => hub.log('告警','名称已存本机，云端同步失败',topic,true));
    }
    hub.log('操作','名称已保存',this.data.topic);
    wx.showToast({ title: '名称已保存', icon: 'success' });
  }
}));
