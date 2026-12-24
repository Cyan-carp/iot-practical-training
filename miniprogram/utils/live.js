const hub = require('./hub');
const device = require('./device');
function toggle() {
  const r = hub.find(this.data.topic);
  if (r && r.hasPower && !r.stateBusy) hub.manual(r.topic,r.stateOn?'off':'on');
}
module.exports = {
  onShow() { this.syncTheme(); hub.watch(this); },
  onHide() { hub.leave(this); },
  onUnload() { hub.leave(this); },
  onPullDownRefresh() { this.manualRefresh().finally(()=>wx.stopPullDownRefresh()); },
  manualRefresh() {
    this.setData({refreshing:true});
    if (this.loadTimers && !this.data.needUid) this.loadTimers();
    return hub.refresh().finally(()=>this.setData({refreshing:false}));
  },
  renderHub({syncError}) {
    const r = hub.find(this.data.topic);
    if (!r) return;
    const value = !r.issue && r.sensor;
    this.setData({online:r.online,onlineLabel:r.onlineLabel,onlineTone:r.onlineTone,
      loaded:true, updateTime:r.time, errorMsg:r.issue || syncError, feedback:r.stateLabel,
      ledKnown:r.stateKnown,ledOn:r.stateOn,switchKnown:r.stateKnown,switchOn:r.stateOn,
      locked:r.stateBusy,heroState:r.stateLabel,heroOn:r.stateOn,rgbOn:r.stateOn,
      rgbActiveHex:r.hex,latestMsg:r.msg || '--',temperature:value?value.temperature:'--',
      humidity:value?value.humidity:'--'},()=>{ if (this.drawHistory) this.drawHistory(); });
  },
  onLedToggle:toggle,
  onSwitchToggle:toggle,
  onQuickSend(e) { hub.manual(this.data.topic,e.currentTarget.dataset.msg); },
  onRgbColorTap(e) { hub.manual(this.data.topic,device.rgbHexMessage(e.currentTarget.dataset.hex)); },
  onRgbOffTap() { hub.manual(this.data.topic,'off'); }
};
