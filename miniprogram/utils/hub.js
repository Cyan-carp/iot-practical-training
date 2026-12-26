// 每个前台页面共用一个轮询器，离开前台停止采集和规则计时。
const api = require('./bemfa');
const d = require('./device');
const cfg = require('../config');
const { SENSOR_TOPIC: main, LED_TOPIC: light, LUX_TOPIC: luxTopic, MOTOR_TOPIC: motorTopic, BEMFA_TYPE: type } = cfg;
const key = 'iot_console_v1';
const defaults = () => ({ events: [], rules: [], scenes: [], hidden: [], pinned: [], types: {}, read: 0 });
let db = Object.assign(defaults(), wx.getStorageSync(key) || {});
let rows = [], busy = new Set(), active = null, tick, request, epoch = 0;
let faults = {}, starts = {}, lastStates = {}, sent = {}, syncTime = '--', syncError = '';
let pollGeneration = 0;
function uid() { return cfg.BEMFA_UID || wx.getStorageSync('bemfa_uid'); }
function clock(ms, date) {
  const t = new Date(ms);
  const pad = n => ('0' + n).slice(-2);
  return (date ? pad(t.getMonth()+1)+'/'+pad(t.getDate())+' ' : '') +
    [t.getHours(),t.getMinutes(),t.getSeconds()].map(pad).join(':');
}
function save() {
  try { wx.setStorageSync(key, db); return true; }
  catch (e) { wx.showToast({ title: '本机空间不足，变更未保存', icon:'none' }); return false; }
}
function log(kind, title, topic = '', alert = false) {
  const at = Date.now();
  const id = Math.max(at, ((db.events[0] || {}).id || 0) + 1);
  db.events.unshift({ id, at, time:clock(at,true), kind, title, topic, alert });
  db.events.length = Math.min(db.events.length, 300);
  save();
}
function fault(id, msg, topic) {
  if (faults[id] === msg) return;
  if (msg) log('告警', msg, topic, true);
  else if (faults[id]) log('状态', '恢复正常 · ' + faults[id], topic);
  faults[id] = msg;
}
function online(raw) {
  if ([true,1,'1','true'].includes(raw)) return true;
  if ([false,0,'0','false'].includes(raw)) return false;
  return null;
}
function roleOf(item) {
  if ([main,light,luxTopic,motorTopic,cfg.BUZZER_TOPIC,cfg.RGB_TOPIC].includes(item.topic)) return d.classifyDevice(item.topic,item);
  return db.types[item.topic] || item.role || d.classifyDevice(item.topic,item);
}
function row(item) {
  const topic = item.topic, role = roleOf(item), state = online(item.online);
  const name = d.resolveTopicName(topic,item.name, role === 'other' ? topic : d.getRoleDefaultName(role));
  const msg = String(item.msg == null ? '' : item.msg).trim();
  const ack = /^ack#(on|off|[a-f0-9]{6})$/i.test(msg);
  const payload = ack ? msg.slice(4) : msg;
  const value = role === 'rgb' ? d.normalizeRgb(payload) : null;
  const sw = value ? (value.on ? 'on' : 'off') : d.normalizeSwitch(payload);
  const hex = value && value.hex;
  const sensor = role === 'sensor' && d.parseSensor(msg);
  const lux = role === 'lux' && d.parseLux(msg);
  const fresh = d.isFresh(item.unix,cfg.ONLINE_TIMEOUT);
  let issue = '';
  if (role === 'sensor') issue = item.failed ? '读取失败' : !msg ? '暂无数据' :
    !sensor ? '数据格式异常' : !fresh ? '数据已过期' : '';
  else if (role === 'lux') issue = item.failed ? '读取失败' : !msg ? '暂无数据' :
    !lux ? '数据格式异常' : !fresh ? '数据已过期' : '';
  const hasPower = role === 'light' || role === 'buzzer' || role === 'motor';
  const action = hex ? '#'+hex : sw === 'on' ? '开' : '关';
  let label = sw ? (ack ? '回执 · ' : '指令 · ') + action : '状态未知';
  if (role === 'sensor') label = issue || sensor.temperature+'℃';
  else if (role === 'lux') label = issue || lux.lux+' lux';
  if (role === 'other' && !sw) label = msg.slice(0,10) || '暂无消息';
  const pending = sent[topic];
  if (pending && ack && Number(item.unix) >= pending.at && Number(item.unix)>pending.previous && payload.toLowerCase() === pending.msg) {
    delete sent[topic]; log('回执','设备确认 · '+action,topic);
  } else if (pending && Date.now()/1000 - pending.at < 12) {
    label = '已发送 · 待确认';
  } else if (pending) {
    if (!pending.expired) { pending.expired = true; log('告警','未收到设备回执',topic,true); }
    if (!ack || Number(item.unix)<=pending.previous) label = '执行未确认';
  }
  return { topic, role, name, key:topic, topicText:topic, msg, unix:Number(item.unix)||0,
    title:role === 'other' ? d.getDeviceTypeLabel(item) || '设备' : d.getRoleTitle(role),
    online:state, onlineLabel:state == null ? '未知' : state ? '在线' : '离线',
    onlineTone:state == null ? 'idle' : state ? 'ok' : 'warn',
    time:item.time || (Number(item.unix) ? clock(item.unix*1000,true) : '--'),
    sensor, lux:lux ? lux.lux : '', issue, hasPower, hex:hex || '', stateKnown:!!sw, stateOn:sw === 'on',
    stateLabel:busy.has(topic) ? '发送中' : label, stateTone:sw === 'on' ? 'info' : 'idle',
    stateBusy:busy.has(topic) || state !== true || !sw || !!(pending && !pending.expired && sent[topic]),
    powerIcon:role === 'buzzer' ? 'icon-bell' : 'icon-power',
    iconClass:role === 'sensor' ? 'icon-thermo' : role === 'lux' ? 'icon-bulb' :
      role === 'motor' ? 'icon-power' : role === 'rgb' ? 'icon-rgb' : 'icon-device',
    isRgbColor:!!hex, badgeStyle:hex ? 'background-color:#'+hex+';' : '',
    pinned:db.pinned.includes(topic), hidden:db.hidden.includes(topic), cloud:item.cloud === true };
}
function snapshot() {
  return { rows, db, syncTime, syncError, loading:!!request,
    unread:db.events.filter(e=>e.alert && e.id>db.read).length };
}
function emit() { if (active) active.renderHub(snapshot()); }
function find(topic) { return rows.find(r=>r.topic===topic); }
function actionName(msg) { return msg === 'on' ? '开启' : msg === 'off' ? '关闭' : '#'+msg; }
async function send(topic,msg,source='手动') {
  const current = find(topic), id = uid(), session = epoch;
  const reason = !id || !active || !current || current.online !== true ? '设备不在线或状态未知' :
    busy.has(topic) || (sent[topic] && !sent[topic].expired) ? '上一条指令仍在处理中' : current.role === 'sensor' || current.role === 'lux' ||
    (!['on','off'].includes(msg) && !(current.role==='rgb' && /^[a-f0-9]{6}$/.test(msg))) ? '不支持此指令' : '';
  if (reason) { log('告警',source+' · '+reason,topic,true); emit(); return false; }
  busy.add(topic);
  const at = Math.floor(Date.now()/1000);
  current.stateBusy = true; current.stateLabel = '发送中'; emit();
  try {
    await api.sendMessage(id,topic,type,msg);
    if (session !== epoch) return false;
    sent[topic] = { at, msg, previous:current.unix };
    log('操作',source+' · '+actionName(msg)+'指令已发送',topic);
    return true;
  } catch (e) {
    if (session === epoch) log('告警',source+' · 发送失败',topic,true);
    return false;
  } finally {
    if (session === epoch) {
      busy.delete(topic);
      const r = find(topic);
      if (r) { r.stateBusy = true; r.stateLabel = sent[topic] ? '已发送 · 待确认' : '发送失败'; }
      emit(); refresh();
    }
  }
}
function manual(topic,msg) {
  return send(topic,msg).then(ok=>wx.showToast({title:ok?'已发送，等待设备回执':'未发送成功，请查看记录',icon:'none'}));
}
function batch(actions,source) {
  return Promise.all(actions.map(a=>send(a.topic,a.msg,source))).then(result=>result.filter(Boolean).length);
}
function run(scene) {
  if (!scene || !scene.actions.length) return;
  const summary = scene.actions.map(a=>a.topic+' · '+actionName(a.msg)).join('、');
  wx.showModal({title:scene.name,content:summary+'。离线设备将跳过。',confirmText:'执行',success:res=>{
    if (res.confirm) batch(scene.actions,'场景 '+scene.name).then(n=>wx.showToast({title:'已发送 '+n+'/'+scene.actions.length+' 条指令',icon:'none'}));
  }});
}
function evaluate(r) {
  for (const rule of db.rules) {
    if (!rule.enabled) { delete starts[rule.id]; continue; }
    if (!r || r.issue || r.online !== true || !r.sensor || r.unix < rule.since) { delete starts[rule.id]; continue; }
    const val = Number(r.sensor[rule.field]);
    const high = rule.direction === 0;
    const hit = high ? val > rule.limit : val < rule.limit;
    if (rule.latched) {
      if (high ? val <= rule.reset : val >= rule.reset) {
        rule.latched = false; delete starts[rule.id]; log('自动化',rule.name+' · 已恢复',main);
      }
      continue;
    }
    if (!hit) { delete starts[rule.id]; continue; }
    const prev = starts[rule.id];
    if (!prev || prev.since!==rule.since || r.unix<prev.last || (r.unix-prev.last)*1000>cfg.ONLINE_TIMEOUT) {
      starts[rule.id]={since:rule.since,first:r.unix,last:r.unix};
    }
    starts[rule.id].last=r.unix;
    if (r.unix - starts[rule.id].first < rule.delay) continue;
    rule.latched = true;
    log('自动化',rule.name+' · '+val+(rule.field==='humidity'?'%':'℃'),main,true);
    if (rule.actions.length) batch(rule.actions,'联动 '+rule.name);
  }
}
function collect(r) {
  const historyKey = 'iot_samples_'+r.topic;
  const history = wx.getStorageSync(historyKey) || [];
  const last = history[history.length-1];
  if (last && last[0]>=r.unix) return;
  if (last && Math.floor(last[0]/60)===Math.floor(r.unix/60)) history.pop();
  history.push([r.unix, +r.sensor.temperature, +r.sensor.humidity]);
  while (history.length && history[0][0]<r.unix-604800) history.shift();
  try { wx.setStorageSync(historyKey,history); }
  catch(e) { fault('space','本机空间不足，历史暂停保存',r.topic); }
}
function collectLux(r) {
  const historyKey = 'iot_samples_'+r.topic;
  const history = wx.getStorageSync(historyKey) || [];
  const last = history[history.length-1];
  if (last && last[0]>=r.unix) return;
  if (last && Math.floor(last[0]/60)===Math.floor(r.unix/60)) history.pop();
  history.push([r.unix, +r.lux]);
  while (history.length && history[0][0]<r.unix-604800) history.shift();
  try { wx.setStorageSync(historyKey,history); }
  catch(e) { fault('space','本机空间不足，历史暂停保存',r.topic); }
}
const safe = p => p.then(value=>({ok:true,value}),()=>({ok:false}));
function refresh() {
  if (request) return request;
  const id = uid(), session = epoch, generation = pollGeneration;
  if (!active || !id) return Promise.resolve();
  const topics = Array.from(new Set([main,light,luxTopic,motorTopic,cfg.BUZZER_TOPIC,cfg.RGB_TOPIC,active.data.topic,...Object.keys(sent).filter(t=>!sent[t].expired)].filter(Boolean)));
  const jobs = [safe(api.getAllTopics(id,type)), ...topics.map(t=>safe(api.getLatestMessage(id,t,type)))];
  request = Promise.all(jobs).then(([all,...messages])=>{
    if (!active || generation!==pollGeneration || session!==epoch || id!==uid()) return;
    const items = new Map(), names = {};
    if (all.ok) {
      syncTime = clock(Date.now());
      all.value.forEach(raw=>{
        const topic = String(raw && raw.topic || '').trim();
        if (!topic) return;
        items.set(topic,Object.assign({},raw,{topic,cloud:true}));
        if (raw.name) names[topic] = raw.name;
      });
      d.cacheCloudTopicNames(names);
    } else rows.forEach(r=>items.set(r.topic,{topic:r.topic,role:r.role,deviceType:r.role,cloud:r.cloud,msg:r.msg,unix:r.unix}));
    syncError = all.ok ? '' : '列表同步失败，在线状态未知';
    fault('sync',syncError,'');
    topics.forEach((topic,i)=>{
      const item = items.get(topic) || {topic};
      const res = messages[i];
      if (res.ok && res.value && (!item.unix || +res.value.unix >= +item.unix)) {
        const {msg,time,unix} = res.value;
        Object.assign(item,{msg,time,unix});
      }
      item.failed = !res.ok && !item.msg;
      fault('req:'+topic,res.ok?'':'最近消息读取失败',topic);
      items.set(topic,item);
    });
    rows = Array.from(items.values()).map(row);
    for (const r of rows) {
      if (r.online !== null) {
        if (lastStates[r.topic]!==r.online && (lastStates[r.topic]!==undefined || !r.online))
          log(r.online?'状态':'告警',r.name+' · '+r.onlineLabel,r.topic,!r.online);
        lastStates[r.topic] = r.online;
      }
      if (r.role === 'sensor') {
        fault('data:'+r.topic,r.issue,r.topic);
        if (!r.issue) collect(r);
      } else if (r.role === 'lux') {
        fault('data:'+r.topic,r.issue,r.topic);
        if (!r.issue) collectLux(r);
      }
    }
    evaluate(find(main));
  }).finally(()=>{ if (session === epoch && generation===pollGeneration) { request=null; emit(); } });
  return request;
}
function watch(page) {
  clearInterval(tick); active = page;
  if (!uid()) return;
  emit(); refresh(); tick = setInterval(refresh,cfg.POLL_INTERVAL);
}
function leave(page) {
  if (page && active!==page) return;
  clearInterval(tick); active=null;
}
function suspend() {
  leave(); starts={}; pollGeneration++; request=null;
  rows.forEach(r=>{
    r.online=null; r.onlineLabel='未知'; r.onlineTone='idle'; r.stateBusy=true;
    if (r.role==='sensor') r.issue='等待更新';
  });
}
function clear() {
  suspend(); epoch++; request=null; rows=[]; db=defaults(); faults={}; lastStates={}; sent={}; busy=new Set();
  syncTime='--'; syncError='';
  wx.getStorageInfoSync().keys.filter(k=>[key,'topic_names','cloud_topic_names','bemfa_uid'].includes(k)||k.startsWith('iot_samples_')).forEach(k=>wx.removeStorageSync(k));
}
function open(topic,role) {
  const page = role==='light' || role==='sensor' || role==='lux' ? role : 'device';
  wx.navigateTo({url:'/pages/'+page+'/'+page+'?topic='+encodeURIComponent(topic)+'&role='+role});
}
function studio(tab) { wx.navigateTo({url:'/pages/studio/studio?tab='+tab}); }
module.exports = { watch,leave,suspend,refresh,clear,find,snapshot,manual,run,open,studio,save,log,clock,actionName,emit };
