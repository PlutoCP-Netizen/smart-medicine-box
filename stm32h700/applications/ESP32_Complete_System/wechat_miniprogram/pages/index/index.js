/**
 * 首页
 */
const app = getApp();

Page({
  data: {
    isConnected: false,
    deviceIP: '',
    envData: {
      temperature: '--',
      humidity: '--',
      gas: '--'
    },
    healthData: {
      heartRate: '--',
      spo2: '--'
    },
    lastUser: '--',
    totalAccess: 0,
    refreshing: false
  },

  onLoad() {
    this.setData({
      deviceIP: app.globalData.deviceIP
    });
  },

  onShow() {
    this.refreshAllData();
  },

  // 下拉刷新
  onPullDownRefresh() {
    this.refreshAllData().then(() => {
      wx.stopPullDownRefresh();
    });
  },

  // 刷新所有数据
  async refreshAllData() {
    this.setData({ refreshing: true });

    try {
      await Promise.all([
        this.getStatus(),
        this.getEnvData(),
        this.getHealthData(),
        this.getRecords()
      ]);
    } catch (err) {
      console.error('刷新数据失败:', err);
    }

    this.setData({ refreshing: false });
  },

  // 获取设备状态
  getStatus() {
    return new Promise((resolve, reject) => {
      wx.request({
        url: `${app.globalData.apiBase}/status`,
        method: 'GET',
        success: (res) => {
          this.setData({
            isConnected: res.data.status === 'online'
          });
          app.globalData.isConnected = res.data.status === 'online';
          resolve(res.data);
        },
        fail: (err) => {
          this.setData({ isConnected: false });
          reject(err);
        }
      });
    });
  },

  // 获取环境数据
  getEnvData() {
    return new Promise((resolve, reject) => {
      wx.request({
        url: `${app.globalData.apiBase}/env`,
        method: 'GET',
        success: (res) => {
          const data = res.data;
          this.setData({
            'envData.temperature': data.temperature.toFixed(1),
            'envData.humidity': data.humidity.toFixed(0),
            'envData.gas': data.gas
          });
          app.globalData.envData = data;
          resolve(data);
        },
        fail: reject
      });
    });
  },

  // 获取健康数据
  getHealthData() {
    return new Promise((resolve, reject) => {
      wx.request({
        url: `${app.globalData.apiBase}/health`,
        method: 'GET',
        success: (res) => {
          const data = res.data;
          this.setData({
            'healthData.heartRate': data.heartRate > 0 ? data.heartRate : '--',
            'healthData.spo2': data.spo2 > 0 ? data.spo2 : '--'
          });
          app.globalData.healthData = data;
          resolve(data);
        },
        fail: reject
      });
    });
  },

  // 获取访问记录
  getRecords() {
    return new Promise((resolve, reject) => {
      wx.request({
        url: `${app.globalData.apiBase}/records`,
        method: 'GET',
        success: (res) => {
          const data = res.data;
          this.setData({
            lastUser: data.lastUser || '--',
            totalAccess: data.totalAccess || 0
          });
          resolve(data);
        },
        fail: reject
      });
    });
  },

  // 快速开门
  quickOpen() {
    wx.showLoading({ title: '正在开门...' });

    wx.request({
      url: `${app.globalData.apiBase}/control`,
      method: 'POST',
      data: { action: 'open' },
      success: (res) => {
        wx.hideLoading();
        if (res.data.status === 'ok') {
          wx.showToast({
            title: '开门成功',
            icon: 'success'
          });
        } else {
          wx.showToast({
            title: '开门失败',
            icon: 'error'
          });
        }
      },
      fail: () => {
        wx.hideLoading();
        wx.showToast({
          title: '连接失败',
          icon: 'error'
        });
      }
    });
  },

  // 跳转到设置页
  goSettings() {
    wx.navigateTo({
      url: '/pages/settings/settings'
    });
  }
});
