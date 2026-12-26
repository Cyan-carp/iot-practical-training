const hub = require('../../utils/hub');
const cfg = require('../../config');
const themeLib = require('../../utils/theme');
const nav = require('../../utils/nav');
const tabs = ['rules','scenes','logs','manage'];
const roles = ['', 'light','buzzer','rgb','motor','sensor','lux','other'];
const kinds = ['全部','告警','操作','自动化','回执','状态'];
const fixed = [cfg.SENSOR_TOPIC,cfg.LUX_TOPIC,cfg.MOTOR_TOPIC,cfg.LED_TOPIC,cfg.RGB_TOPIC,cfg.BUZZER_TOPIC];
const toast = title => wx.showToast({title,icon:'none'});
const db = () => hub.snapshot().db;
const actionText = a => ((hub.find(a.topic)||{}).name || a.topic)+' · '+hub.actionName(a.msg);
function describe(item) {
  const unit=item.field==='temperature'?'℃':'%';
  return Object.assign({},item,{
    condition:(unit==='℃'?'温度':'湿度')+(item.direction?'低于':'高于')+item.limit+unit+' 持续 '+item.delay+' 秒，恢复线 '+item.reset+unit,
    summary:item.actions.map(actionText).join('，') || '仅记录告警'
  });
}
Page({
  data:{theme:'light',tab:'rules',main:cfg.SENSOR_TOPIC,tabs,labels:['联动','场景','记录','管理'],
    roleNames:['自动识别','灯光','蜂鸣器','RGB 灯','直流电机','温湿度','光敏','普通设备'],
    metrics:['温度 ℃','湿度 %'],directions:['高于','低于'],kinds,filter:0,draft:null,
    rules:[],scenes:[],events:[],devices:[],unread:0,limit:40},
  onLoad(options) {
    const tab=tabs.includes(options.tab)?options.tab:'rules';
    this.setData(Object.assign(nav.getNavMetrics(),{tab}));
  },
  onShow() { this.setData({theme:themeLib.getTheme()}); hub.watch(this); },
  onHide() { hub.leave(this); },
  onUnload() { hub.leave(this); },
  onPullDownRefresh() { hub.refresh().finally(()=>wx.stopPullDownRefresh()); },
  back() { if (this.data.draft) this.cancel(); else wx.navigateBack(); },
  changeTab(e) {
    if (this.data.draft) return toast('请先保存或取消编辑');
    this.setData({tab:e.currentTarget.dataset.tab},()=>hub.emit());
  },
  renderHub({rows,db,unread,syncError}) {
    const {tab,filter,limit}=this.data;
    const patch={unread,syncError};
    if (tab==='logs') {
      const list=db.events.filter(e=>!filter || (filter===1?e.alert:e.kind===kinds[filter]));
      Object.assign(patch,{events:list.slice(0,limit),more:list.length>limit,read:db.read});
    } else if (tab==='manage') {
      patch.devices=rows.map(r=>({topic:r.topic,name:r.name,role:r.role,title:r.title,onlineLabel:r.onlineLabel,
        pinned:db.pinned.includes(r.topic),hidden:db.hidden.includes(r.topic),fixed:fixed.includes(r.topic),
        type:roles.indexOf(db.types[r.topic] || '')}));
    } else patch[tab]=db[tab].map(describe);
    this.setData(patch);
  },
  filter(e) { this.setData({filter:Number(e.currentTarget.dataset.index),limit:40},()=>hub.emit()); },
  more() { this.setData({limit:this.data.limit+40},()=>hub.emit()); },
  markRead() { db().read=(db().events[0]||{}).id || 0; hub.save(); hub.emit(); },
  detail(e) { const {topic,role}=e.currentTarget.dataset; hub.open(topic,role); },
  layout(e) {
    const {topic,key}=e.currentTarget.dataset;
    const list=db()[key];
    if (list.includes(topic)) list.splice(list.indexOf(topic),1); else list.push(topic);
    const r=hub.find(topic); if (r) r[key]=list.includes(topic);
    hub.save(); hub.emit();
  },
  assign(e) {
    const topic=e.currentTarget.dataset.topic;
    if (fixed.includes(topic)) return;
    const role=roles[Number(e.detail.value)];
    if (role) db().types[topic]=role; else delete db().types[topic];
    db().rules.forEach(rule=>{
      if (rule.actions.some(a=>a.topic===topic)) { rule.enabled=false; rule.latched=false; }
    });
    hub.log('操作','调整设备类型，关联规则已停用',topic); hub.emit(); hub.refresh();
  },
  edit(e) {
    const tab=this.data.tab;
    const original=db()[tab].find(i=>i.id===e.currentTarget.dataset.id);
    const draft=original?JSON.parse(JSON.stringify(original)):{name:'',field:'temperature',direction:0,limit:'30',reset:'28',delay:'10',actions:[]};
    this.setData({draft,actionLabels:draft.actions.map(actionText)});
    wx.pageScrollTo({scrollTop:0,duration:0});
  },
  cancel() { this.setData({draft:null,targets:null}); },
  field(e) {
    const key=e.currentTarget.dataset.key;
    let value=e.detail.value;
    if (key==='field') value=Number(value)?'humidity':'temperature';
    if (key==='direction') value=Number(value);
    this.setData({['draft.'+key]:value});
  },
  chooseTarget() {
    const targets=hub.snapshot().rows.filter(r=>r.hasPower || r.role==='rgb');
    if (!targets.length) return toast('暂无可控制设备');
    this.setData({targets:targets.map(r=>({topic:r.topic,name:r.name,role:r.role,onlineLabel:r.onlineLabel}))});
  },
  closeTargets() { this.setData({targets:null}); },
  chooseAction(e) {
    const target=this.data.targets[e.currentTarget.dataset.index];
    const actions=target.role==='rgb'?['off','ff0000','00ff00','0000ff','ffffff']:['on','off'];
    wx.showActionSheet({itemList:target.role==='rgb'?['关闭','红色','绿色','蓝色','白色']:['开启','关闭'],success:res=>{
      const list=this.data.draft.actions.filter(a=>a.topic!==target.topic);
      list.push({topic:target.topic,msg:actions[res.tapIndex]});
      this.setData({'draft.actions':list,actionLabels:list.map(actionText),targets:null});
    }});
  },
  removeAction(e) {
    const list=this.data.draft.actions.slice(); list.splice(e.currentTarget.dataset.index,1);
    this.setData({'draft.actions':list,actionLabels:list.map(actionText)});
  },
  save() {
    const {draft,tab}=this.data;
    const name=draft.name.trim();
    if (!name) return toast('请填写名称');
    const list=db()[tab];
    if (list.some(i=>i.name===name && i.id!==draft.id)) return toast('名称已存在');
    const item={id:draft.id || 'i'+Date.now(),name,actions:draft.actions};
    if (tab==='rules') {
      const {field,direction}=draft;
      const [limit,reset,delay]=[draft.limit,draft.reset,draft.delay].map(v=>String(v).trim()===''?NaN:Number(v));
      const valid=n=>Number.isFinite(n) && (field==='humidity'?n>=0 && n<=100:n>=-50 && n<=125);
      if (!valid(limit) || !valid(reset)) return toast(field==='humidity'?'湿度范围 0 至 100':'温度范围 -50 至 125');
      if (direction?reset<=limit:reset>=limit) return toast(direction?'恢复值应高于阈值':'恢复值应低于阈值');
      if (!Number.isInteger(delay) || delay<0 || delay>86400) return toast('持续时间为 0 至 86400 整秒');
      Object.assign(item,{field,direction,limit,reset,delay,enabled:false,latched:false,since:0});
    } else if (!item.actions.length) return toast('请至少添加一个动作');
    const index=list.findIndex(i=>i.id===item.id);
    if (index<0) list.unshift(item); else list[index]=item;
    hub.log('操作',(tab==='rules'?'保存规则（已停用） · ':'保存场景 · ')+name);
    this.cancel(); hub.emit();
  },
  enable(e) {
    const rule=db().rules.find(i=>i.id===e.currentTarget.dataset.id);
    rule.enabled=e.detail.value; rule.latched=false; rule.since=Math.floor(Date.now()/1000)+1;
    hub.log('操作',(rule.enabled?'启用规则 · ':'停用规则 · ')+rule.name); hub.emit();
  },
  run(e) { hub.run(db().scenes.find(i=>i.id===e.currentTarget.dataset.id)); },
  remove(e) {
    const tab=this.data.tab,id=e.currentTarget.dataset.id;
    wx.showModal({title:tab==='rules'?'删除规则？':'删除场景？',confirmText:'删除',success:res=>{
      if (!res.confirm) return;
      const list=db()[tab],index=list.findIndex(i=>i.id===id);
      if (index<0) return;
      const item=list.splice(index,1)[0];hub.log('操作','已删除 · '+item.name);hub.emit();
    }});
  }
});
