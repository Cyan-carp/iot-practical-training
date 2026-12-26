const hub = require('../../utils/hub');
const cfg = require('../../config');
const themeLib = require('../../utils/theme');
const nav = require('../../utils/nav');
const tabs = ['rules','scenes','logs','manage'];
const roles = ['', 'light','buzzer','rgb','motor','sensor','lux','other'];
const kinds = ['全部','离线','失败'];
const fixed = [cfg.SENSOR_TOPIC,cfg.LUX_TOPIC,cfg.MOTOR_TOPIC,cfg.LED_TOPIC,cfg.RGB_TOPIC,cfg.BUZZER_TOPIC];
const fields = ['temperature','humidity','lux'];
const fieldNames = ['温度 ℃','湿度 %','光照度 lux'];
const fieldText = { temperature:'温度', humidity:'湿度', lux:'光照度' };
const fieldUnit = { temperature:'℃', humidity:'%', lux:'lux' };
const modes = ['满足全部','满足任一'];
const defaults = {
  temperature: { field:'temperature', direction:0, limit:'30', reset:'28', delay:'10' },
  humidity: { field:'humidity', direction:0, limit:'70', reset:'60', delay:'10' },
  lux: { field:'lux', direction:1, limit:'100', reset:'200', delay:'5' }
};
const toast = title => wx.showToast({title,icon:'none'});
const db = () => hub.snapshot().db;
const plainActionText = a => ((hub.find(a.topic)||{}).name || a.topic)+' · '+hub.actionName(a.msg);
const actionText = a => {
  const delay=Number(a.delay) || 0;
  return ((hub.find(a.topic)||{}).name || a.topic)+' · '+hub.actionName(a.msg)+(delay>0?'（延迟 '+delay+' 秒）':'');
};
function describeRule(item) {
  const conditions=Array.isArray(item.conditions)?item.conditions:[];
  const conditionLines=conditions.map(c=>{
    const unit=fieldUnit[c.field] || '℃';
    return (fieldText[c.field] || '温度')+' '+(c.direction?'低于':'高于')+' '+c.limit+unit+' · 持续 '+c.delay+' 秒 · 恢复 '+c.reset+unit;
  });
  return Object.assign({},item,{
    modeLabel:conditions.length>1?(item.mode==='any'?'满足任一':'满足全部'):'',
    conditionLines,
    summary:item.actions.map(actionText).join('，') || '未设置动作',
    status:item.enabled?(item.latched?'已触发，等待恢复':'已启用'):'已停用',
    tone:!item.enabled?'is-idle':item.latched?'is-warn':'is-ok'
  });
}
function describeScene(item) {
  return Object.assign({},item,{summary:item.actions.map(actionText).join('，')});
}
Page({
  data:{theme:'light',tab:'rules',main:cfg.SENSOR_TOPIC,luxTopic:cfg.LUX_TOPIC,tabs,labels:['联动','场景','记录','管理'],
    roleNames:['自动识别','灯光','蜂鸣器','RGB 灯','直流电机','温湿度','光敏','普通设备'],
    metrics:fieldNames,directions:['高于','低于'],modes,kinds,filter:0,draft:null,targets:null,
    rgbPicker:null,rgbHex:'',rgbColors:cfg.RGB_COLORS || [],actionLabels:[],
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
      const list=db.events.filter(e=>(e.kind==='离线'||e.kind==='失败') && (!filter || e.kind===kinds[filter]));
      Object.assign(patch,{events:list.slice(0,limit),more:list.length>limit,read:db.read});
    } else if (tab==='manage') {
      patch.devices=rows.map(r=>({topic:r.topic,name:r.name,role:r.role,title:r.title,onlineLabel:r.onlineLabel,
        pinned:db.pinned.includes(r.topic),hidden:db.hidden.includes(r.topic),fixed:fixed.includes(r.topic),
        type:roles.indexOf(db.types[r.topic] || '')}));
    } else if (tab==='rules') patch.rules=db.rules.map(describeRule);
    else patch.scenes=db.scenes.map(describeScene);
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
      if (!rule.actions.some(a=>a.topic===topic)) return;
      if (rule.enabled) hub.cancelRule(rule.id,'关联设备类型变更，取消延迟动作');
      rule.enabled=false; rule.latched=false;
      (rule.conditions||[]).forEach(c=>{c.latched=false;});
    });
    hub.emit(); hub.refresh();
  },
  edit(e) {
    const tab=this.data.tab;
    const original=db()[tab].find(i=>i.id===e.currentTarget.dataset.id);
    let draft;
    if (original) {
      draft=JSON.parse(JSON.stringify(original));
      if (tab==='rules') {
        draft.mode=draft.mode==='any'?'any':'all';
        draft.conditions=(draft.conditions||[]).map(c=>({field:c.field,direction:c.direction?1:0,
          limit:String(c.limit),reset:String(c.reset),delay:String(c.delay)}));
      }
    } else if (tab==='rules') {
      draft={name:'',mode:'all',conditions:[Object.assign({},defaults.temperature)],actions:[]};
    } else draft={name:'',actions:[]};
    draft.actions=(draft.actions||[]).map(a=>({topic:a.topic,msg:a.msg,delay:String(Number(a.delay)||0)}));
    this.setData({draft,actionLabels:draft.actions.map(plainActionText),targets:null,rgbPicker:null,rgbHex:''});
    wx.pageScrollTo({scrollTop:0,duration:0});
  },
  cancel() { this.setData({draft:null,targets:null,rgbPicker:null,rgbHex:''}); },
  setMode(e) { this.setData({'draft.mode':e.currentTarget.dataset.mode==='any'?'any':'all'}); },
  field(e) {
    const key=e.currentTarget.dataset.key;
    let value=e.detail.value;
    if (key==='mode') value=Number(value)===1?'any':'all';
    this.setData({['draft.'+key]:value});
  },
  conditionField(e) {
    const {index,key}=e.currentTarget.dataset;
    let value=e.detail.value;
    if (key==='field') value=fields[Number(value)] || 'temperature';
    if (key==='direction') value=Number(value)?1:0;
    this.setData({['draft.conditions['+index+'].'+key]:value});
  },
  addCondition() {
    const list=this.data.draft.conditions;
    if (list.length>=fields.length) return toast('最多添加三个条件');
    const available=fields.filter(f=>!list.some(c=>c.field===f));
    if (!available.length) return toast('每个指标只能添加一次');
    const append=field=>{
      this.setData({'draft.conditions':list.concat([Object.assign({},defaults[field])])});
    };
    if (available.length===1) return append(available[0]);
    wx.showActionSheet({itemList:available.map(f=>fieldNames[fields.indexOf(f)]),success:res=>append(available[res.tapIndex])});
  },
  removeCondition(e) {
    const list=this.data.draft.conditions.slice();
    list.splice(e.currentTarget.dataset.index,1);
    this.setData({'draft.conditions':list});
  },
  chooseTarget() {
    const targets=hub.snapshot().rows.filter(r=>r.hasPower || r.role==='rgb');
    if (!targets.length) return toast('暂无可控制设备');
    this.setData({targets:targets.map(r=>({topic:r.topic,name:r.name,role:r.role,onlineLabel:r.onlineLabel})),rgbPicker:null,rgbHex:''});
  },
  closeTargets() { this.setData({targets:null}); },
  chooseAction(e) {
    const target=this.data.targets[e.currentTarget.dataset.index];
    if (target.role==='rgb') {
      this.setData({rgbPicker:{topic:target.topic,name:target.name},rgbHex:'',targets:null});
      return;
    }
    wx.showActionSheet({itemList:['开启','关闭'],success:res=>this.applyAction(target.topic,res.tapIndex===0?'on':'off')});
  },
  applyAction(topic,msg) {
    const actions=this.data.draft.actions;
    const old=actions.find(a=>a.topic===topic);
    const list=actions.filter(a=>a.topic!==topic);
    list.push({topic,msg,delay:old?old.delay:'0'});
    this.setData({'draft.actions':list,actionLabels:list.map(plainActionText),targets:null,rgbPicker:null,rgbHex:''});
  },
  pickRgb(e) {
    const picker=this.data.rgbPicker;
    if (picker) this.applyAction(picker.topic,e.currentTarget.dataset.msg);
  },
  rgbInput(e) { this.setData({rgbHex:e.detail.value}); },
  confirmRgb() {
    const picker=this.data.rgbPicker;
    if (!picker) return;
    const hex=String(this.data.rgbHex||'').trim().toLowerCase().replace(/^#/,'');
    if (!/^[0-9a-f]{6}$/.test(hex)) return toast('请输入 6 位十六进制颜色，如 ff8800');
    this.applyAction(picker.topic,hex);
  },
  closeRgbPicker() { this.setData({rgbPicker:null,rgbHex:''}); },
  removeAction(e) {
    const list=this.data.draft.actions.slice(); list.splice(e.currentTarget.dataset.index,1);
    this.setData({'draft.actions':list,actionLabels:list.map(plainActionText)});
  },
  actionDelay(e) {
    const index=e.currentTarget.dataset.index;
    const actions=this.data.draft.actions.slice();
    actions[index]=Object.assign({},actions[index],{delay:e.detail.value});
    this.setData({'draft.actions':actions,actionLabels:actions.map(plainActionText)});
  },
  save() {
    const {draft,tab}=this.data;
    const name=draft.name.trim();
    if (!name) return toast('请填写名称');
    const list=db()[tab];
    if (list.some(i=>i.name===name && i.id!==draft.id)) return toast('名称已存在');
    const delays=draft.actions.map(a=>String(a.delay).trim()===''?0:Number(a.delay));
    if (delays.some(d=>!Number.isInteger(d) || d<0 || d>86400)) return toast('动作延迟为 0 至 86400 整秒');
    const actions=draft.actions.map((a,i)=>({topic:a.topic,msg:a.msg,delay:delays[i]}));
    const item={id:draft.id || 'i'+Date.now(),name,actions};
    if (tab==='rules') {
      const conds=draft.conditions;
      if (!conds.length) return toast('请至少添加一个条件');
      const seen={};
      const normalized=[];
      for (const c of conds) {
        const field=c.field, direction=c.direction?1:0;
        if (!fields.includes(field)) return toast('条件指标无效');
        if (seen[field]) return toast('每个指标只能添加一次');
        seen[field]=true;
        const [limit,reset,delay]=[c.limit,c.reset,c.delay].map(v=>String(v).trim()===''?NaN:Number(v));
        const valid=n=>Number.isFinite(n) && (field==='humidity'?(n>=0&&n<=100):field==='lux'?(n>=0&&n<=65535):(n>=-50&&n<=125));
        if (!valid(limit) || !valid(reset)) {
          return toast(field==='lux'?'光照度范围 0 至 65535 lux':field==='humidity'?'湿度范围 0 至 100':'温度范围 -50 至 125');
        }
        if (direction?reset<=limit:reset>=limit) return toast(direction?'恢复值应高于阈值':'恢复值应低于阈值');
        if (!Number.isInteger(delay) || delay<0 || delay>86400) return toast('持续时间为 0 至 86400 整秒');
        normalized.push({field,direction,limit,reset,delay,latched:false});
      }
      Object.assign(item,{mode:draft.mode==='any'?'any':'all',conditions:normalized,enabled:false,latched:false,since:0});
    } else if (!item.actions.length) return toast('请至少添加一个动作');
    if (tab==='rules' && draft.id) hub.cancelRule(draft.id,'规则已更新，取消延迟动作');
    const index=list.findIndex(i=>i.id===item.id);
    if (index<0) list.unshift(item); else list[index]=item;
    this.cancel(); hub.emit();
  },
  enable(e) {
    const rule=db().rules.find(i=>i.id===e.currentTarget.dataset.id);
    if (!rule) return;
    rule.enabled=e.detail.value; rule.latched=false;
    (rule.conditions||[]).forEach(c=>{c.latched=false;});
    rule.since=Math.floor(Date.now()/1000)+1;
    if (!rule.enabled) hub.cancelRule(rule.id);
    hub.emit();
  },
  run(e) { hub.run(db().scenes.find(i=>i.id===e.currentTarget.dataset.id)); },
  remove(e) {
    const tab=this.data.tab,id=e.currentTarget.dataset.id;
    wx.showModal({title:tab==='rules'?'删除规则？':'删除场景？',confirmText:'删除',success:res=>{
      if (!res.confirm) return;
      const list=db()[tab],index=list.findIndex(i=>i.id===id);
      if (index<0) return;
      if (tab==='rules') hub.cancelRule(id);
      list.splice(index,1);hub.emit();
    }});
  }
});
