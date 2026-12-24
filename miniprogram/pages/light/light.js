const config = require('../../config');
const bemfa = require('../../utils/bemfa');
const device = require('../../utils/device');
const nav = require('../../utils/nav');
const timerLib = require('../../utils/timer');
const themeLib = require('../../utils/theme');

const UID_STORAGE_KEY = 'bemfa_uid';

const hub = require('../../utils/hub');
const live = require('../../utils/live');
Page(Object.assign({}, live, {
  data: {
    theme: 'light',
    uid: '',
    needUid: false,
    name: '照明灯光',
    nameDraft: '照明灯光',
    topic: config.LED_TOPIC,
    pollInterval: config.POLL_INTERVAL / 1000,
    online: false,
    onlineLabel: '未知',
    onlineTone: 'idle',
    ledOn: false,
    ledKnown: false,
    ledBusy: false,
    updateTime: '--',
    errorMsg: '',
    loaded: false,
    refreshing: false,
    polling: false,
    timerList: [],
    timerLoaded: false,
    timerLoading: false,
    timerError: '',
    timerBusy: false,
    timerTime: '07:00',
    timerAction: 'on',
    weekItems: timerLib.buildWeekItems(),
    statusBarHeight: 20,
    navHeight: 44,
    navRight: 104
  },

  onLoad(options) {
    this.setData(nav.getNavMetrics());
    this.syncTheme();
    const topic = options && options.topic ? decodeURIComponent(options.topic) : config.LED_TOPIC;
    this.setData({ topic });
    this.syncName();
    const saved = wx.getStorageSync(UID_STORAGE_KEY) || '';
    const uid = config.BEMFA_UID || saved;
    this.setData({ uid, needUid: !uid });
    if (uid) {
      this.loadTimers();
    }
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
    const name = device.resolveTopicName(this.data.topic, '', '照明灯光');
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
    const name = device.saveTopicName(topic, text, '照明灯光');
    this.setData({ name, nameDraft: name });
    if (uid && topic) {
      bemfa.modifyName(uid, topic, config.BEMFA_TYPE, name).catch(() => hub.log('告警','名称已存本机，云端同步失败',topic,true));
    }
    hub.log('操作','名称已保存',this.data.topic);
    wx.showToast({ title: '名称已保存', icon: 'success' });
  },

  // 巴法云云端定时任务
  loadTimers() {
    const { uid } = this.data;
    if (!uid) {
      return Promise.resolve();
    }
    const version = this.timerVersion = (this.timerVersion || 0) + 1;
    this.setData({ timerLoading: true, timerError: '' });
    const { BEMFA_TYPE } = config;
    return bemfa.getTimerList(uid, this.data.topic, BEMFA_TYPE)
      .then((list) => {
        if (this.data.uid !== uid || this.timerVersion !== version) {
          return;
        }
        const timerList = (Array.isArray(list) ? list : []).map((item) => ({
          id: item.id,
          time: timerLib.formatTime(item.time),
          enabled: item.status === 1,
          actionLabel: timerLib.actionLabel(item.msg),
          weekText: timerLib.formatWeek(item.week)
        }));
        this.setData({ timerList, timerLoading: false, timerLoaded: true });
      })
      .catch((err) => {
        if (this.data.uid !== uid || this.timerVersion !== version) {
          return;
        }
        this.setData({
          timerLoading: false,
          timerLoaded: true,
          timerError: (err && err.message) || '定时读取失败'
        });
      });
  },

  onTimerTimeChange(e) {
    this.setData({ timerTime: e.detail.value });
  },

  onTimerActionTap(e) {
    const action = e.currentTarget.dataset.action;
    if (action === 'on' || action === 'off') {
      this.setData({ timerAction: action });
    }
  },

  onWeekTap(e) {
    const index = Number(e.currentTarget.dataset.index);
    const weekItems = this.data.weekItems.map((item, i) => {
      if (i === index) {
        return Object.assign({}, item, { active: !item.active });
      }
      return item;
    });
    this.setData({ weekItems });
  },

  addTimer() {
    const { uid, timerBusy, timerTime, timerAction, weekItems } = this.data;
    if (!uid || timerBusy) {
      return;
    }
    const week = weekItems.filter((item) => item.active).map((item) => item.value);
    if (!week.length) {
      wx.showToast({ title: '请至少选择一天', icon: 'none' });
      return;
    }
    const time = timerLib.toApiTime(timerTime);
    if (!time) {
      wx.showToast({ title: '请选择执行时间', icon: 'none' });
      return;
    }
    const msg = timerAction === 'on' ? 'on' : 'off';
    this.setData({ timerBusy: true });
    wx.showLoading({ title: '添加中', mask: true });
    bemfa.addTimer(uid, this.data.topic, config.BEMFA_TYPE, { time, msg, week })
      .then(() => {
        wx.hideLoading();
        this.setData({ timerBusy: false });
        hub.log('操作','定时已添加',this.data.topic);
        wx.showToast({ title: '定时已添加', icon: 'success' });
        return this.loadTimers();
      })
      .catch((err) => {
        wx.hideLoading();
        this.setData({ timerBusy: false });
        hub.log('告警','定时添加失败',this.data.topic,true);
        wx.showToast({ title: (err && err.message) || '添加失败', icon: 'none' });
      });
  },

  findTimer(id) {
    return this.data.timerList.find((item) => String(item.id) === String(id));
  },

  onTimerEnableTap(e) {
    const { uid, timerBusy } = this.data;
    if (!uid || timerBusy) {
      return;
    }
    const timer = this.findTimer(e.currentTarget.dataset.id);
    if (!timer) {
      return;
    }
    this.setData({ timerBusy: true });
    const request = timer.enabled
      ? bemfa.disableTimer(uid, this.data.topic, config.BEMFA_TYPE, timer.id)
      : bemfa.enableTimer(uid, this.data.topic, config.BEMFA_TYPE, timer.id);
    request.then(() => {
      this.setData({ timerBusy: false });
      hub.log('操作',timer.enabled ? '定时已禁用' : '定时已启用',this.data.topic);
      wx.showToast({ title: timer.enabled ? '定时已禁用' : '定时已启用', icon: 'success' });
      return this.loadTimers();
    }).catch((err) => {
      this.setData({ timerBusy: false });
      hub.log('告警','定时操作失败',this.data.topic,true);
        wx.showToast({ title: (err && err.message) || '操作失败', icon: 'none' });
    });
  },

  onTimerDeleteTap(e) {
    const { uid, timerBusy } = this.data;
    if (!uid || timerBusy) {
      return;
    }
    const timer = this.findTimer(e.currentTarget.dataset.id);
    if (!timer) {
      return;
    }
    wx.showModal({
      title: '删除定时任务',
      content: '确定删除 ' + timer.time + '（' + timer.actionLabel + '）的定时吗？',
      confirmText: '删除',
      confirmColor: '#d92d20',
      success: (res) => {
        if (res.confirm) {
          this.deleteTimer(timer.id);
        }
      }
    });
  },

  deleteTimer(id) {
    const { uid, timerBusy } = this.data;
    if (!uid || timerBusy) {
      return;
    }
    this.setData({ timerBusy: true });
    wx.showLoading({ title: '删除中', mask: true });
    bemfa.deleteTimer(uid, this.data.topic, config.BEMFA_TYPE, id)
      .then(() => {
        wx.hideLoading();
        this.setData({ timerBusy: false });
        hub.log('操作','定时已删除',this.data.topic);
        wx.showToast({ title: '定时已删除', icon: 'success' });
        return this.loadTimers();
      })
      .catch((err) => {
        wx.hideLoading();
        this.setData({ timerBusy: false });
        hub.log('告警','定时删除失败',this.data.topic,true);
        wx.showToast({ title: (err && err.message) || '删除失败', icon: 'none' });
      });
  }
}));
