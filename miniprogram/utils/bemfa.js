// 巴法云 HTTP API 封装
// 消息接口文档：https://cloud.bemfa.com/docs/src/api_device.html
// 定时接口文档：https://cloud.bemfa.com/docs/src/api_time.html
// 域名：https://apis.bemfa.com（需在小程序后台配置 request 合法域名）
const API_BASE = 'https://apis.bemfa.com';

function parseResponse(res, resolve, reject) {
  const body = res.data || {};
  if (res.statusCode === 200 && body.code === 0) {
    resolve(body.data);
    return;
  }
  reject(new Error(body.message || body.msg || ('请求失败(' + res.statusCode + ')')));
}

function request(path, data) {
  return new Promise((resolve, reject) => {
    wx.request({
      url: API_BASE + path,
      method: 'GET',
      data,
      timeout: 8000,
      success(res) {
        parseResponse(res, resolve, reject);
      },
      fail(err) {
        reject(new Error((err && err.errMsg) || '网络异常'));
      }
    });
  });
}

function requestJson(path, payload) {
  return new Promise((resolve, reject) => {
    wx.request({
      url: API_BASE + path,
      method: 'POST',
      header: { 'content-type': 'application/json' },
      data: payload,
      timeout: 8000,
      success(res) {
        parseResponse(res, resolve, reject);
      },
      fail(err) {
        reject(new Error((err && err.errMsg) || '网络异常'));
      }
    });
  });
}

// 获取主题最新一条消息，返回 { msg, time, unix } 或 null
function getLatestMessage(uid, topic, type) {
  return request('/va/getmsg', { uid, topic, type, num: 1 }).then((data) => {
    if (!Array.isArray(data) || data.length === 0) {
      return null;
    }
    return data[0];
  });
}

// 向主题发布消息（type=3 为 TCP 协议设备）
function sendMessage(uid, topic, type, msg) {
  return request('/va/sendMessage', { uid, topic, type, msg });
}

// 获取当前账号下所有主题（用于同步巴法云控制台新增的设备）
function getAllTopics(uid, type) {
  return request('/vb/api/v2/allTopic', { openID: uid, type }).then((data) => {
    if (Array.isArray(data)) {
      return data;
    }
    if (data && Array.isArray(data.data)) {
      return data.data;
    }
    return [];
  });
}

// 修改主题昵称（/va 系列参数名为 uid / topic）
function modifyName(uid, topic, type, name) {
  return requestJson('/va/modifyName', { uid, topic, type, name });
}

// 获取设备定时任务列表
function getTimerList(uid, topic, type) {
  return request('/vb/delay/v1/timeList', {
    openID: uid,
    topicID: topic,
    type
  }).then((data) => {
    if (Array.isArray(data)) {
      return data;
    }
    if (data && Array.isArray(data.data)) {
      return data.data;
    }
    return [];
  });
}

// 添加定时任务：options = { time: 'HH:MM:SS', msg: 'on'|'off', week: [0..6] }
function addTimer(uid, topic, type, options) {
  const payload = {
    openID: uid,
    topicID: topic,
    type,
    time: options.time,
    msg: options.msg
  };
  if (Array.isArray(options.week) && options.week.length) {
    payload.week = options.week;
  }
  return requestJson('/vb/delay/v1/addTime', payload);
}

function timerTaskRequest(path, uid, topic, type, id) {
  return requestJson(path, {
    openID: uid,
    topicID: topic,
    type,
    id
  });
}

function enableTimer(uid, topic, type, id) {
  return timerTaskRequest('/vb/delay/v1/enableTime', uid, topic, type, id);
}

function disableTimer(uid, topic, type, id) {
  return timerTaskRequest('/vb/delay/v1/disableTime', uid, topic, type, id);
}

function deleteTimer(uid, topic, type, id) {
  return timerTaskRequest('/vb/delay/v1/deleteTime', uid, topic, type, id);
}

module.exports = {
  getLatestMessage,
  sendMessage,
  getAllTopics,
  modifyName,
  getTimerList,
  addTimer,
  enableTimer,
  disableTimer,
  deleteTimer
};
