/**
 * 智能药箱微信小程序 - 主程序
 * 作者：幽浮喵
 * 日期：2026-03-23
 */

App({
  globalData: {
    // ESP32设备IP地址（需要根据实际情况修改）
    deviceIP: '192.168.1.100',

    // API基础路径
    apiBase: '',

    // 设备连接状态
    isConnected: false,

    // 环境数据
    envData: {
      temperature: 0,
      humidity: 0,
      gas: 0
    },

    // 健康数据
    healthData: {
      heartRate: 0,
      spo2: 0
    }
  },

  onLaunch() {
    // 初始化API基础路径
    this.globalData.apiBase = `http://${this.globalData.deviceIP}/api`;

    // 检查设备连接
    this.checkConnection();
  },

  // 检查设备连接状态
  checkConnection() {
    const that = this;
    wx.request({
      url: `${this.globalData.apiBase}/status`,
      method: 'GET',
      timeout: 5000,
      success(res) {
        that.globalData.isConnected = res.data.status === 'online';
        console.log('设备连接成功:', res.data);
      },
      fail(err) {
        that.globalData.isConnected = false;
        console.log('设备连接失败:', err);
      }
    });
  },

  // 设置设备IP
  setDeviceIP(ip) {
    this.globalData.deviceIP = ip;
    this.globalData.apiBase = `http://${ip}/api`;
    this.checkConnection();
  }
});
