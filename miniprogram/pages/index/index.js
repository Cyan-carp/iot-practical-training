const config = require('../../config');
const bemfa = require('../../utils/bemfa');
const device = require('../../utils/device');
const nav = require('../../utils/nav');
const themeLib = require('../../utils/theme');

const UID_STORAGE_KEY = 'bemfa_uid';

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
    this.initNav();
    this.syncTheme();
    this.cloudItems = [];
    this.busyTopics = {};
    this.rgbColorsByTopic = {};
    const saved = wx.getStorageSync(UID_STORAGE_KEY) || '';
    const uid = config.BEMFA_UID || saved;
    this.setData({ uid, needUid: !uid });
    if (uid) {
      this.startPolling();
    }
  },

  onShow() {
    this.syncTheme();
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

  initNav() {
    this.setData(nav.getNavMetrics());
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

  openSensorDetail() {
    const topic = this.data.sensorTopic;
    wx.navigateTo({
      url: '/pages/sensor/sensor' + (topic ? '?topic=' + encodeURIComponent(topic) : '')
    });
  },

  openDeviceDetail(e) {
    const dataset = e.currentTarget.dataset || {};
    const topic = dataset.topic || '';
    const role = dataset.role || 'other';
    let url = '';
    if (role === 'sensor') {
      url = '/pages/sensor/sensor' + (topic ? '?topic=' + encodeURIComponent(topic) : '');
    } else if (role === 'light') {
      url = '/pages/light/light' + (topic ? '?topic=' + encodeURIComponent(topic) : '');
    } else {
      const params = [];
      if (topic) {
        params.push('topic=' + encodeURIComponent(topic));
      }
      params.push('role=' + encodeURIComponent(role));
      url = '/pages/device/device?' + params.join('&');
    }
    wx.navigateTo({ url });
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

  normalizeCloudItems(list) {
    const items = [];
    if (!Array.isArray(list)) {
      return { items, names: {} };
    }
    const names = {};
    list.forEach((raw) => {
      const topic = String((raw && raw.topic) || '').trim();
      if (!topic) {
        return;
      }
      const name = raw.name ? String(raw.name) : '';
      if (name) {
        names[topic] = name;
      }
      const meta = {
        topic,
        name,
        msg: messageText(raw.msg).trim(),
        online: !!raw.online,
        deviceType: raw.deviceType || raw.tid || '',
        tid: raw.tid || raw.deviceType || '',
        time: raw.time || '',
        unix: raw.unix || 0
      };
      meta.role = device.classifyDevice(topic, meta);
      items.push(meta);
    });
    return { items, names };
  },

  buildExtraCard(item) {
    const role = item.role || 'other';
    const topic = item.topic;
    const fallback = role === 'other' ? topic : device.getRoleDefaultName(role);
    const name = device.resolveTopicName(topic, item.name, fallback);
    let title = device.getRoleTitle(role);
    if (role === 'other') {
      title = device.getDeviceTypeLabel(item) || '设备';
    }
    const card = {
      key: topic,
      role,
      title,
      topic,
      topicText: topic,
      name,
      hasPower: role === 'light' || role === 'buzzer',
      powerIcon: role === 'buzzer' ? 'icon-bell' : 'icon-power',
      stateBusy: !!this.busyTopics[topic],
      stateOn: false,
      stateKnown: false,
      stateLabel: '未知',
      stateTone: 'idle',
      badgeStyle: '',
      isRgbColor: false,
      iconClass: 'icon-device'
    };
    if (card.hasPower) {
      const state = device.normalizeSwitch(item.msg);
      card.stateKnown = !!state;
      card.stateOn = state === 'on';
      card.stateLabel = state ? (state === 'on' ? '已开启' : '已关闭') : '未知';
      card.stateTone = card.stateOn ? 'info' : 'idle';
    } else if (role === 'rgb') {
      card.iconClass = 'icon-rgb';
      const parsed = device.normalizeRgb(item.msg);
      if (parsed) {
        card.stateKnown = true;
        card.stateOn = parsed.on;
        if (parsed.hex) {
          this.rgbColorsByTopic[topic] = parsed.hex;
        }
        const hex = parsed.hex || this.rgbColorsByTopic[topic] || '';
        if (card.stateOn && hex) {
          card.badgeStyle = 'background-color:#' + hex + ';';
          card.isRgbColor = true;
        }
      }
      card.stateLabel = card.stateKnown ? (card.stateOn ? '已开启' : '已关闭') : '未知';
      card.stateTone = card.stateOn ? 'info' : 'idle';
    } else if (role === 'sensor') {
      card.iconClass = 'icon-thermo';
      const parsed = device.parseSensor(item.msg);
      card.stateOn = !!item.online || !!parsed;
      card.stateKnown = !!parsed || !!item.online;
      card.stateLabel = parsed ? (parsed.temperature + '℃') : (item.online ? '在线' : '离线');
      card.stateTone = parsed || item.online ? 'ok' : 'idle';
    } else {
      card.iconClass = 'icon-device';
      const msg = String(item.msg || '').trim();
      card.stateOn = !!item.online;
      card.stateKnown = !!msg || !!item.online;
      card.stateLabel = msg ? (msg.length > 6 ? msg.slice(0, 6) : msg) : (item.online ? '在线' : '离线');
      card.stateTone = msg ? 'info' : (item.online ? 'ok' : 'idle');
    }
    return card;
  },

  buildCards(ledState, cloudItems) {
    const items = Array.isArray(cloudItems) ? cloudItems : [];
    const sensorTopic = config.SENSOR_TOPIC;
    const ledTopic = config.LED_TOPIC;
    const cloudSensor = items.find((item) => item.topic === sensorTopic);
    const cloudLed = items.find((item) => item.topic === ledTopic);
    const cloudBuzzer = items.find((item) => item.topic === config.BUZZER_TOPIC) ||
      items.find((item) => item.role === 'buzzer');
    const cloudRgb = items.find((item) => item.topic === config.RGB_TOPIC) ||
      items.find((item) => item.role === 'rgb');
    const buzzerTopic = (cloudBuzzer && cloudBuzzer.topic) || config.BUZZER_TOPIC || '';
    const rgbTopic = (cloudRgb && cloudRgb.topic) || config.RGB_TOPIC || '';

    const sensorName = device.resolveTopicName(
      sensorTopic,
      cloudSensor ? cloudSensor.name : '',
      '温湿度传感器'
    );
    const ledName = device.resolveTopicName(ledTopic, cloudLed ? cloudLed.name : '', '照明灯光');
    const buzzerName = buzzerTopic
      ? device.resolveTopicName(buzzerTopic, cloudBuzzer ? cloudBuzzer.name : '', '蜂鸣器')
      : '蜂鸣器';
    const rgbName = rgbTopic
      ? device.resolveTopicName(rgbTopic, cloudRgb ? cloudRgb.name : '', 'RGB 灯')
      : 'RGB 灯';

    const ledOn = !!ledState.on;
    const ledKnown = !!ledState.known;
    const ledCard = {
      key: ledTopic || 'pending-light',
      role: 'light',
      title: '灯光状态',
      topic: ledTopic,
      topicText: ledTopic || '未接入',
      name: ledName,
      hasPower: !!ledTopic,
      powerIcon: 'icon-power',
      stateBusy: ledTopic ? !!this.busyTopics[ledTopic] : false,
      stateOn: ledOn,
      stateKnown: ledKnown,
      stateLabel: ledKnown ? (ledOn ? '已开启' : '已关闭') : '未知',
      stateTone: ledOn ? 'info' : 'idle',
      badgeStyle: '',
      isRgbColor: false,
      iconClass: 'icon-power'
    };

    let buzzerOn = false;
    let buzzerKnown = false;
    let buzzerLabel = '待接入';
    let buzzerTone = 'idle';
    if (buzzerTopic) {
      const state = cloudBuzzer ? device.normalizeSwitch(cloudBuzzer.msg) : null;
      buzzerKnown = !!state;
      buzzerOn = state === 'on';
      buzzerLabel = state ? (state === 'on' ? '已开启' : '已关闭') : '未知';
      buzzerTone = buzzerOn ? 'info' : 'idle';
    }
    const buzzerCard = {
      key: buzzerTopic || 'pending-buzzer',
      role: 'buzzer',
      title: '蜂鸣器',
      topic: buzzerTopic,
      topicText: buzzerTopic || '未接入',
      name: buzzerName,
      hasPower: !!buzzerTopic,
      powerIcon: 'icon-bell',
      stateBusy: buzzerTopic ? !!this.busyTopics[buzzerTopic] : false,
      stateOn: buzzerOn,
      stateKnown: buzzerKnown,
      stateLabel: buzzerLabel,
      stateTone: buzzerTone,
      badgeStyle: '',
      isRgbColor: false,
      iconClass: 'icon-bell'
    };

    let rgbOn = false;
    let rgbKnown = false;
    let rgbLabel = '待接入';
    let rgbTone = 'idle';
    let rgbBadgeStyle = '';
    let rgbIsColor = false;
    if (rgbTopic) {
      const parsed = cloudRgb ? device.normalizeRgb(cloudRgb.msg) : null;
      if (parsed) {
        rgbKnown = true;
        rgbOn = parsed.on;
        if (parsed.hex) {
          this.rgbColorsByTopic[rgbTopic] = parsed.hex;
        }
        const hex = parsed.hex || this.rgbColorsByTopic[rgbTopic] || '';
        if (rgbOn && hex) {
          rgbBadgeStyle = 'background-color:#' + hex + ';';
          rgbIsColor = true;
        }
      }
      rgbLabel = rgbKnown ? (rgbOn ? '已开启' : '已关闭') : '未知';
      rgbTone = rgbOn ? 'info' : 'idle';
    }
    const rgbCard = {
      key: rgbTopic || 'pending-rgb',
      role: 'rgb',
      title: 'RGB 灯',
      topic: rgbTopic,
      topicText: rgbTopic || '未接入',
      name: rgbName,
      hasPower: false,
      powerIcon: 'icon-power',
      stateBusy: rgbTopic ? !!this.busyTopics[rgbTopic] : false,
      stateOn: rgbOn,
      stateKnown: rgbKnown,
      stateLabel: rgbLabel,
      stateTone: rgbTone,
      badgeStyle: rgbBadgeStyle,
      isRgbColor: rgbIsColor,
      iconClass: 'icon-rgb'
    };

    const usedTopics = [sensorTopic, ledTopic, buzzerTopic, rgbTopic].filter(Boolean);
    const extras = items
      .filter((item) => usedTopics.indexOf(item.topic) === -1)
      .map((item) => this.buildExtraCard(item));

    return {
      sensorName,
      deviceCards: [ledCard, buzzerCard, rgbCard].concat(extras)
    };
  },

  refresh(manual) {
    const { uid } = this.data;
    if (!uid || this.data.polling) {
      return Promise.resolve();
    }
    this.setData({ polling: true, refreshing: !!manual });
    const { SENSOR_TOPIC, LED_TOPIC, BEMFA_TYPE, ONLINE_TIMEOUT } = config;
    const syncRequest = bemfa.getAllTopics(uid, BEMFA_TYPE)
      .then((list) => ({ ok: true, list }))
      .catch((err) => ({ ok: false, error: (err && err.message) || '云端同步失败' }));
    return Promise.all([
      syncRequest,
      bemfa.getLatestMessage(uid, SENSOR_TOPIC, BEMFA_TYPE),
      bemfa.getLatestMessage(uid, LED_TOPIC, BEMFA_TYPE)
    ]).then(([syncResult, sensorMsg, ledMsg]) => {
      if (this.data.uid !== uid) {
        return;
      }
      const patch = { polling: false, refreshing: false, loaded: true, errorMsg: '' };
      if (sensorMsg) {
        const parsed = device.parseSensor(sensorMsg.msg);
        if (parsed) {
          patch.temperature = parsed.temperature;
          patch.humidity = parsed.humidity;
          patch.deviceStatus = parsed.status || '在线';
        }
        const online = device.isFresh(sensorMsg.unix, ONLINE_TIMEOUT);
        patch.online = online;
        patch.deviceLabel = online ? '在线' : '离线';
        patch.deviceTone = online ? 'ok' : 'warn';
        patch.updateTime = sensorMsg.time || '--';
      } else {
        patch.online = false;
        patch.deviceStatus = '未知';
        patch.deviceLabel = '未知';
        patch.deviceTone = 'idle';
        patch.temperature = '--';
        patch.humidity = '--';
        patch.updateTime = '--';
      }
      let ledOn = false;
      let ledKnown = false;
      if (ledMsg && typeof ledMsg.msg === 'string') {
        const state = device.normalizeSwitch(ledMsg.msg);
        ledOn = state === 'on';
        ledKnown = !!state;
      }
      if (syncResult.ok) {
        const normalized = this.normalizeCloudItems(syncResult.list);
        device.cacheCloudTopicNames(normalized.names);
        this.cloudItems = normalized.items;
        patch.syncError = '';
        patch.deviceCount = normalized.items.length;
      } else {
        patch.syncError = syncResult.error || '云端同步失败';
        patch.deviceCount = (this.cloudItems || []).length;
      }
      const cards = this.buildCards({ on: ledOn, known: ledKnown }, this.cloudItems || []);
      patch.sensorTopic = SENSOR_TOPIC;
      patch.sensorName = cards.sensorName;
      patch.deviceCards = cards.deviceCards;
      this.setData(patch);
    }).catch((err) => {
      if (this.data.uid !== uid) {
        return;
      }
      // 请求失败不覆盖上次读数，只提示失败，由用户重试或等待下一次轮询
      this.setData({
        polling: false,
        refreshing: false,
        loaded: true,
        errorMsg: (err && err.message) || '请求失败'
      });
    });
  },

  setCardBusy(topic, busy) {
    if (busy) {
      this.busyTopics[topic] = true;
    } else {
      delete this.busyTopics[topic];
    }
    const deviceCards = this.data.deviceCards.map((card) => {
      if (card.topic === topic) {
        return Object.assign({}, card, { stateBusy: busy });
      }
      return card;
    });
    this.setData({ deviceCards });
  },

  updateCardState(topic, patch) {
    const deviceCards = this.data.deviceCards.map((card) => {
      if (card.topic === topic) {
        return Object.assign({}, card, patch);
      }
      return card;
    });
    this.setData({ deviceCards });
  },

  onCardPowerTap(e) {
    const topic = (e.currentTarget.dataset || {}).topic;
    const { uid, deviceCards } = this.data;
    if (!uid || !topic) {
      return;
    }
    const card = deviceCards.find((item) => item.topic === topic);
    if (!card || !card.hasPower || card.stateBusy) {
      return;
    }
    this.controlDevicePower(topic, !card.stateOn);
  },

  controlDevicePower(topic, on) {
    const { uid, deviceCards } = this.data;
    if (!uid) {
      return;
    }
    const card = deviceCards.find((item) => item.topic === topic);
    if (!card || card.stateBusy) {
      return;
    }
    const msg = on ? 'on' : 'off';
    this.setCardBusy(topic, true);
    wx.showLoading({ title: '下发中', mask: true });
    bemfa.sendMessage(uid, topic, config.BEMFA_TYPE, msg)
      .then(() => {
        wx.hideLoading();
        this.setCardBusy(topic, false);
        this.updateCardState(topic, {
          stateOn: on,
          stateKnown: true,
          stateLabel: on ? '已开启' : '已关闭',
          stateTone: on ? 'info' : 'idle'
        });
        wx.showToast({ title: on ? '已发送开启指令' : '已发送关闭指令', icon: 'success' });
      })
      .catch((err) => {
        wx.hideLoading();
        this.setCardBusy(topic, false);
        wx.showToast({ title: (err && err.message) || '下发失败', icon: 'none' });
      });
  },

  onUidInput(e) {
    this.uidInput = e.detail.value;
  },

  saveUid() {
    const uid = (this.uidInput || '').trim();
    if (!uid) {
      wx.showToast({ title: '请输入私钥 UID', icon: 'none' });
      return;
    }
    wx.setStorageSync(UID_STORAGE_KEY, uid);
    this.uidInput = '';
    this.cloudItems = [];
    this.busyTopics = {};
    this.rgbColorsByTopic = {};
    this.setData({
      uid,
      needUid: false,
      errorMsg: '',
      syncError: '',
      loaded: false,
      refreshing: false,
      polling: false,
      deviceCards: [],
      deviceCount: 0
    });
    this.startPolling();
  }
});
