const hub = require('../../utils/hub');
const config = require('../../config');


const nav = require('../../utils/nav');
const themeLib = require('../../utils/theme');

const UID_STORAGE_KEY = 'bemfa_uid';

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
    this.setData(Object.assign(nav.getNavMetrics(), {
      fixed: !!config.BEMFA_UID, needUid: !(config.BEMFA_UID || wx.getStorageSync(UID_STORAGE_KEY))
    }));
  },
  onShow() { this.syncTheme(); hub.watch(this); },
  onHide() { hub.leave(this); },
  onUnload() { hub.leave(this); },
  onPullDownRefresh() { this.manualRefresh().finally(() => wx.stopPullDownRefresh()); },
  manualRefresh() {
    this.setData({ refreshing:true });
    return hub.refresh().finally(()=>this.setData({ refreshing:false }));
  },
  openDeviceDetail(e) {
    const {topic,role} = e.currentTarget.dataset;
    hub.open(topic,role);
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

  renderHub({rows,syncTime,syncError}) {
    const devices = rows.filter(r=>r.cloud);
    this.setData({devices,deviceCount:devices.length,syncTime,syncError,loading:!rows.length});
  },
  clearUid() {
    wx.showModal({
      title: '更换连接私钥',
      content: '将清除本机 UID、历史、改名、规则、场景、布局和日志。云端定时不受影响。继续吗？',
      confirmText: '继续',
      success: (res) => {
        if (!res.confirm) {
          return;
        }
        hub.clear();
        wx.reLaunch({ url: '/pages/index/index' });
      }
    });
  }
});
