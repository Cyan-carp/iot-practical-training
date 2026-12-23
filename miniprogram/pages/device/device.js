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

  onShow() {
    this.syncTheme();
    this.syncName();
    if (this.data.uid && this.data.topic && !this.timer) {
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
    if (!this.data.uid || !this.data.topic) {
      return;
    }
    this.refresh(true);
  },

  refresh(manual) {
    const { uid, topic, role } = this.data;
    if (!uid || !topic || this.data.polling) {
      return Promise.resolve();
    }
    this.setData({ polling: true, refreshing: !!manual });
    const { BEMFA_TYPE, ONLINE_TIMEOUT } = config;
    const syncRequest = bemfa.getAllTopics(uid, BEMFA_TYPE)
      .then((list) => ({ ok: true, list }))
      .catch((err) => ({ ok: false, error: (err && err.message) || '云端同步失败' }));
    return Promise.all([
      syncRequest,
      bemfa.getLatestMessage(uid, topic, BEMFA_TYPE)
    ]).then(([syncResult, msgItem]) => {
      if (this.data.uid !== uid || this.data.topic !== topic) {
        return;
      }
      const patch = { polling: false, refreshing: false, loaded: true, errorMsg: '' };
      let onlineKnown = false;
      let online = false;
      if (syncResult.ok && Array.isArray(syncResult.list)) {
        const cloudItem = syncResult.list.find((item) => item && item.topic === topic);
        if (cloudItem) {
          onlineKnown = true;
          online = !!cloudItem.online;
        }
      }
      if (!onlineKnown && msgItem) {
        onlineKnown = true;
        online = device.isFresh(msgItem.unix, ONLINE_TIMEOUT);
      }
      if (onlineKnown) {
        patch.online = online;
        patch.onlineLabel = online ? '在线' : '离线';
        patch.onlineTone = online ? 'ok' : 'warn';
      } else {
        patch.online = false;
        patch.onlineLabel = '未知';
        patch.onlineTone = 'idle';
      }
      const rawMsg = msgItem && typeof msgItem.msg === 'string' ? msgItem.msg.trim() : '';
      patch.latestMsgRaw = rawMsg;
      patch.latestMsg = rawMsg || '--';
      patch.updateTime = msgItem && msgItem.time ? msgItem.time : '--';
      if (role === 'buzzer') {
        const state = device.normalizeSwitch(rawMsg);
        patch.switchOn = state === 'on';
        patch.switchKnown = !!state;
        patch.heroState = state ? (state === 'on' ? '已开启' : '已关闭') : '状态未知';
        patch.heroOn = state === 'on';
      } else if (role === 'rgb') {
        const parsed = device.normalizeRgb(rawMsg);
        if (parsed) {
          patch.rgbOn = parsed.on;
          patch.rgbKnown = true;
          if (parsed.hex) {
            patch.rgbActiveHex = parsed.hex;
          }
          patch.heroState = parsed.on ? '已开启' : '已关闭';
          patch.heroOn = parsed.on;
        } else {
          if (rawMsg) {
            patch.rgbOn = false;
            patch.rgbKnown = false;
          }
          patch.heroState = '状态未知';
          patch.heroOn = false;
        }
      } else {
        patch.heroState = rawMsg ? (rawMsg.length > 8 ? rawMsg.slice(0, 8) : rawMsg) : '暂无消息';
        patch.heroOn = online;
      }
      this.setData(patch);
    }).catch((err) => {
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

  onSwitchToggle() {
    const { uid, topic, switchBusy } = this.data;
    if (!uid || !topic || switchBusy) {
      return;
    }
    this.controlSwitch(!this.data.switchOn);
  },

  controlSwitch(on) {
    const { uid, topic, switchBusy } = this.data;
    if (!uid || !topic || switchBusy) {
      return;
    }
    const msg = on ? 'on' : 'off';
    this.setData({ switchBusy: true });
    wx.showLoading({ title: '下发中', mask: true });
    bemfa.sendMessage(uid, topic, config.BEMFA_TYPE, msg)
      .then(() => {
        wx.hideLoading();
        this.setData({
          switchBusy: false,
          switchOn: on,
          switchKnown: true,
          latestMsg: msg,
          latestMsgRaw: msg,
          heroState: on ? '已开启' : '已关闭',
          heroOn: on,
          errorMsg: ''
        });
        wx.showToast({ title: on ? '已发送开启指令' : '已发送关闭指令', icon: 'success' });
      })
      .catch((err) => {
        wx.hideLoading();
        this.setData({ switchBusy: false });
        wx.showToast({ title: (err && err.message) || '下发失败', icon: 'none' });
      });
  },

  onRgbColorTap(e) {
    const { uid, topic, rgbBusy } = this.data;
    if (!uid || !topic || rgbBusy) {
      return;
    }
    const hex = device.rgbHexMessage(e.currentTarget.dataset.hex);
    if (!/^[0-9a-f]{6}$/.test(hex)) {
      return;
    }
    this.controlRgb(hex);
  },

  onRgbOffTap() {
    const { uid, topic, rgbBusy } = this.data;
    if (!uid || !topic || rgbBusy) {
      return;
    }
    this.controlRgb('off');
  },

  controlRgb(msg) {
    const { uid, topic, rgbBusy } = this.data;
    if (!uid || !topic || rgbBusy) {
      return;
    }
    const isOff = msg === 'off';
    this.setData({ rgbBusy: true });
    wx.showLoading({ title: '下发中', mask: true });
    bemfa.sendMessage(uid, topic, config.BEMFA_TYPE, msg)
      .then(() => {
        wx.hideLoading();
        const patch = {
          rgbBusy: false,
          rgbKnown: true,
          rgbOn: !isOff,
          latestMsg: msg,
          latestMsgRaw: msg,
          heroState: isOff ? '已关闭' : '已开启',
          heroOn: !isOff,
          errorMsg: ''
        };
        if (!isOff) {
          patch.rgbActiveHex = msg;
        }
        this.setData(patch);
        wx.showToast({ title: isOff ? '已发送 RGB 关闭' : '已发送 RGB 颜色', icon: 'success' });
      })
      .catch((err) => {
        wx.hideLoading();
        this.setData({ rgbBusy: false });
        wx.showToast({ title: (err && err.message) || '下发失败', icon: 'none' });
      });
  },

  onQuickSend(e) {
    const msg = (e.currentTarget.dataset || {}).msg;
    const { uid, topic, quickBusy } = this.data;
    if (!uid || !topic || !msg || quickBusy) {
      return;
    }
    this.setData({ quickBusy: true });
    wx.showLoading({ title: '下发中', mask: true });
    bemfa.sendMessage(uid, topic, config.BEMFA_TYPE, msg)
      .then(() => {
        wx.hideLoading();
        this.setData({
          quickBusy: false,
          latestMsg: msg,
          latestMsgRaw: msg,
          heroState: msg.length > 8 ? msg.slice(0, 8) : msg,
          heroOn: msg === 'on',
          errorMsg: ''
        });
        wx.showToast({ title: '指令已发送', icon: 'success' });
      })
      .catch((err) => {
        wx.hideLoading();
        this.setData({ quickBusy: false });
        wx.showToast({ title: (err && err.message) || '下发失败', icon: 'none' });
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
    const { uid, topic, fallbackName } = this.data;
    if (!topic) {
      return;
    }
    const name = device.saveTopicName(topic, text, fallbackName);
    this.setData({ name, nameDraft: name });
    if (uid) {
      bemfa.modifyName(uid, topic, config.BEMFA_TYPE, name).catch(() => {});
    }
    wx.showToast({ title: '名称已保存', icon: 'success' });
  }
});
