const bemfa = require('../../utils/bemfa');
const config = require('../../config');

const device = require('../../utils/device');
const nav = require('../../utils/nav');
const themeLib = require('../../utils/theme');

const UID_STORAGE_KEY = 'bemfa_uid';

const hub = require('../../utils/hub');
const live = require('../../utils/live');
Page(Object.assign({}, live, {
  data: {
    theme: 'light',
    uid: '',
    needUid: false,
    role: 'other',
    topic: '',
    topicText: '未接入',
    title: '设备',
    name: '设备',
    nameDraft: '设备',
    fallbackName: '设备',
    missingTopic: false,
    heroIcon: 'icon-device',
    heroState: '状态未知',
    heroOn: false,
    pollInterval: config.POLL_INTERVAL / 1000,
    online: false,
    onlineLabel: '未知',
    onlineTone: 'idle',
    latestMsg: '--',
    latestMsgRaw: '',
    updateTime: '--',
    errorMsg: '',
    loaded: false,
    refreshing: false,
    polling: false,
    switchOn: false,
    switchKnown: false,
    switchBusy: false,
    quickBusy: false,
    rgbColors: config.RGB_COLORS || [],
    rgbOn: false,
    rgbKnown: false,
    rgbBusy: false,
    rgbActiveHex: '',
    statusBarHeight: 20,
    navHeight: 44,
    navRight: 104
  },

  onLoad(options) {
    this.setData(nav.getNavMetrics());
    this.syncTheme();
    const role = (options && options.role) || 'other';
    const topic = options && options.topic ? decodeURIComponent(options.topic) : '';
    let title = '设备';
    let fallbackName = topic || '设备';
    let heroIcon = 'icon-device';
    if (role === 'buzzer') {
      title = '蜂鸣器';
      fallbackName = '蜂鸣器';
      heroIcon = 'icon-bell';
    } else if (role === 'rgb') {
      title = 'RGB 灯';
      fallbackName = 'RGB 灯';
      heroIcon = 'icon-rgb';
    } else if (role === 'motor') {
      title = '直流电机';
      fallbackName = '直流电机';
      heroIcon = 'icon-power';
    }
    const name = device.resolveTopicName(topic, '', fallbackName);
    const saved = wx.getStorageSync(UID_STORAGE_KEY) || '';
    const uid = config.BEMFA_UID || saved;
    this.setData({
      uid,
      needUid: !uid,
      role,
      topic,
      topicText: topic || '未接入',
      title,
      name,
      nameDraft: name,
      fallbackName,
      heroIcon,
      missingTopic: !topic
    });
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
    const name = device.resolveTopicName(this.data.topic, '', this.data.fallbackName);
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

  onNameInput(e) {
    this.setData({ nameDraft: e.detail.value });
  },

  saveName() {
    const text = (this.data.nameDraft || '').trim();
    if (!text) {
      wx.showToast({ title: '名称不能为空', icon: 'none' });
      return;
    }
    const { uid, topic, fallbackName } = this.data;
    if (!topic) {
      return;
    }
    const name = device.saveTopicName(topic, text, fallbackName);
    this.setData({ name, nameDraft: name });
    if (uid) {
      bemfa.modifyName(uid, topic, config.BEMFA_TYPE, name).catch(() => hub.log('告警','名称已存本机，云端同步失败',topic,true));
    }
    hub.log('操作','名称已保存',this.data.topic);
    wx.showToast({ title: '名称已保存', icon: 'success' });
  }
}));
