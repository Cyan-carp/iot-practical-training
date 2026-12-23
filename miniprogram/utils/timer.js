// 巴法云定时的星期与时间格式处理（week：0=周日，1~6=周一~周六）
const WEEK_LABELS = { 0: '日', 1: '一', 2: '二', 3: '三', 4: '四', 5: '五', 6: '六' };
const WEEK_ORDER = [1, 2, 3, 4, 5, 6, 0];

function buildWeekItems(selected) {
  const list = Array.isArray(selected) ? selected : WEEK_ORDER;
  return WEEK_ORDER.map((value) => ({
    value,
    label: WEEK_LABELS[value],
    active: list.indexOf(value) !== -1
  }));
}

function formatWeek(week) {
  const list = Array.isArray(week) ? week : [];
  const sorted = WEEK_ORDER.filter((value) => list.indexOf(value) !== -1);
  if (!sorted.length) {
    return '未设置';
  }
  if (sorted.length === 7) {
    return '每天';
  }
  if (sorted.length === 5 && sorted.indexOf(0) === -1 && sorted.indexOf(6) === -1) {
    return '工作日';
  }
  if (sorted.length === 2 && sorted.indexOf(0) !== -1 && sorted.indexOf(6) !== -1) {
    return '周末';
  }
  return sorted.map((value) => '周' + WEEK_LABELS[value]).join('、');
}

// "22:30:21" -> "22:30"
function formatTime(time) {
  const text = String(time || '');
  if (/^\d{2}:\d{2}/.test(text)) {
    return text.slice(0, 5);
  }
  return text || '--';
}

// 时间选择器返回 "HH:MM"，巴法定时接口需要 "HH:MM:SS"
function toApiTime(time) {
  const text = String(time || '').trim();
  if (/^\d{2}:\d{2}:\d{2}$/.test(text)) {
    return text;
  }
  if (/^\d{2}:\d{2}$/.test(text)) {
    return text + ':00';
  }
  return '';
}

function actionLabel(msg) {
  const text = typeof msg === 'string' ? msg.trim() : '';
  if (text === 'on') {
    return '开灯';
  }
  if (text === 'off') {
    return '关灯';
  }
  return text || '未知动作';
}

module.exports = {
  buildWeekItems,
  formatWeek,
  formatTime,
  toApiTime,
  actionLabel
};
