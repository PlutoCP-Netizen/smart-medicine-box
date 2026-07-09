// API请求工具函数
const app = getApp();

/**
 * 获取最新传感器数据
 */
function getLatestData() {
  return new Promise((resolve, reject) => {
    wx.request({
      url: app.globalData.serverUrl + '/sensor/latest',
      method: 'GET',
      success: (res) => {
        if (res.statusCode === 200) {
          resolve(res.data);
        } else {
          reject(new Error('请求失败'));
        }
      },
      fail: (err) => {
        reject(err);
      }
    });
  });
}

/**
 * 获取历史数据
 * @param {string} type - 数据类型: temperature/humidity/gas
 * @param {number} limit - 数据条数
 */
function getHistoryData(type, limit = 20) {
  return new Promise((resolve, reject) => {
    wx.request({
      url: app.globalData.serverUrl + '/sensor/history',
      method: 'GET',
      data: {
        type: type,
        limit: limit
      },
      success: (res) => {
        if (res.statusCode === 200) {
          resolve(res.data);
        } else {
          reject(new Error('请求失败'));
        }
      },
      fail: (err) => {
        reject(err);
      }
    });
  });
}

/**
 * WebSocket连接（实时数据推送）
 */
function connectWebSocket() {
  const socketUrl = 'wss://your-server.com/ws';

  wx.connectSocket({
    url: socketUrl,
    success: () => {
      console.log('WebSocket连接成功');
    },
    fail: (err) => {
      console.error('WebSocket连接失败:', err);
    }
  });

  wx.onSocketOpen(() => {
    console.log('WebSocket已打开');
  });

  wx.onSocketMessage((res) => {
    console.log('收到WebSocket消息:', res.data);
    // 这里可以处理实时推送的数据
  });

  wx.onSocketError((err) => {
    console.error('WebSocket错误:', err);
  });

  wx.onSocketClose(() => {
    console.log('WebSocket已关闭');
    // 可以在这里实现重连逻辑
  });
}

module.exports = {
  getLatestData,
  getHistoryData,
  connectWebSocket
};
