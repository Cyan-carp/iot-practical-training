const hub = require('../../utils/hub');
const config = require('../../config');


const nav = require('../../utils/nav');
const themeLib = require('../../utils/theme');

const UID_STORAGE_KEY = 'bemfa_uid';

Page({
  data: {
    theme: 'light',
    pageName: 'devices',
    uid: '',
    needUid: true,
    online: false,
    deviceStatus: '未知',
    deviceLabel: '未知',
    deviceTone: 'idle',
    temperature: '--',
    humidity: '--',
    sensorTopic: config.SENSOR_TOPIC,
    sensorName: '温湿度传感器',
    extraSensors: [],
    deviceCards: [],
    syncError: '',
    deviceCount: 0,
    updateTime: '--',
    errorMsg: '',
    loaded: false,
    refreshing: false,
    polling: false,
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

  switchToDevices() {},

  switchToInfo() {
    wx.redirectTo({
      url: '/pages/info/info',
      fail: () => wx.reLaunch({ url: '/pages/info/info' })
    });
  },

  openSensorDetail() { hub.open(config.SENSOR_TOPIC,'sensor'); },
  openOverviewSensor(e) {
    const {topic,role} = e.currentTarget.dataset;
    if (topic) hub.open(topic,role);
  },
  enter(e) { hub.studio(e.currentTarget.dataset.tab); },
  renderHub({rows,db,syncError,unread}) {
    const sensor = hub.find(config.SENSOR_TOPIC);
    const value = sensor && !sensor.issue && sensor.sensor;
    const extraSensors = rows
      .filter(r => (r.role === 'lux' || r.role === 'sensor') && r.topic !== config.SENSOR_TOPIC && !r.hidden)
      .map(r => ({
        topic: r.topic,
        role: r.role,
        name: r.name,
        title: r.title,
        onlineLabel: r.onlineLabel,
        iconClass: r.iconClass,
        value: r.role === 'lux' ? (r.issue ? '--' : (r.lux || '--')) : '--',
        unit: r.role === 'lux' ? 'lux' : ''
      }));
    const devices = rows.filter(r=>r.topic!==config.SENSOR_TOPIC && r.role!=='sensor' && r.role!=='lux' && !r.hidden)
      .sort((a,b)=>Number(b.pinned)-Number(a.pinned));
    const online = rows.filter(r=>r.online).length;
    const scenes = db.scenes.slice();
    const actions = devices.filter(r=>r.hasPower || r.role==='rgb').map(r=>({topic:r.topic,msg:'off'}));
    if (actions.length) scenes.unshift({id:'off',name:'全部关闭',actions});
    this.setData({extraSensors,deviceCards:devices,scenes,unread,syncError,loaded:!!sensor,
      deviceTone:syncError?'warn':online?'ok':'idle',deviceLabel:syncError?'未知':online+'/'+rows.length+' 在线',
      sensorName:sensor?sensor.name:'温湿度传感器', sensorStatus:sensor?sensor.onlineLabel:'未知',
      updateTime:sensor?sensor.time:'--', errorMsg:sensor?sensor.issue:'',
      temperature:value?value.temperature:'--',humidity:value?value.humidity:'--'});
  },
  execute(e) { hub.run(this.data.scenes[e.currentTarget.dataset.index]); },
  onCardPowerTap(e) {
    const r = hub.find(e.currentTarget.dataset.topic);
    if (!r || !r.hasPower) return;
    if (r.stateBusy) return hub.open(r.topic,r.role);
    hub.manual(r.topic,r.stateOn?'off':'on');
  },
  onUidInput(e) { this.uidInput=e.detail.value; },
  saveUid() {
    const uid=(this.uidInput || '').trim();
    if (!uid) return wx.showToast({title:'请输入私钥 UID',icon:'none'});
    wx.setStorageSync(UID_STORAGE_KEY,uid);
    this.uidInput=''; this.setData({needUid:false}); hub.watch(this);
  }
});
