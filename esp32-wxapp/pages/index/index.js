// 实时监测页面逻辑
const app = getApp();

Page({
  data: {
    temperature: 0,
    humidity: 0,
    gas: 0,
    heartRate: 0,
    spo2: 0,
    updateTime: '--:--:--',
    connected: false
  },

  onLoad() {
    console.log('实时监测页面加载');
    this.refreshData();

    // 每5秒自动刷新一次
    this.timer = setInterval(() => {
      this.refreshData();
    }, 5000);
  },

  onUnload() {
    // 页面卸载时清除定时器
    if (this.timer) {
      clearInterval(this.timer);
    }
  },

  // 刷新数据
  refreshData() {
    wx.showLoading({
      title: '加载中...',
      mask: true
    });

    // 方式1：从服务器获取数据（需要后端API）
    wx.request({
      url: app.globalData.serverUrl + '/sensor/latest',
      method: 'GET',
      success: (res) => {
        if (res.statusCode === 200 && res.data) {
          this.updateSensorData(res.data);
        }
      },
      fail: (err) => {
        console.error('获取数据失败:', err);
        // 失败时使用模拟数据（测试用）
        this.useMockData();
      },
      complete: () => {
        wx.hideLoading();
      }
    });
  },

  // 更新传感器数据
  updateSensorData(data) {
    const now = new Date();
    const timeStr = `${now.getHours().toString().padStart(2, '0')}:${now.getMinutes().toString().padStart(2, '0')}:${now.getSeconds().toString().padStart(2, '0')}`;

    this.setData({
      temperature: data.temperature || 0,
      humidity: data.humidity || 0,
      gas: data.gas || 0,
      heartRate: data.heartRate || 0,
      spo2: data.spo2 || 0,
      updateTime: timeStr,
      connected: true
    });

    // 保存到全局数据
    app.globalData.sensorData = {
      temperature: data.temperature,
      humidity: data.humidity,
      gas: data.gas,
      heartRate: data.heartRate,
      spo2: data.spo2,
      updateTime: timeStr
    };
  },

  // 使用模拟数据（测试用）
  useMockData() {
    const mockData = {
      temperature: (20 + Math.random() * 10).toFixed(1),
      humidity: (50 + Math.random() * 20).toFixed(0),
      gas: Math.floor(200 + Math.random() * 200),
      heartRate: Math.floor(60 + Math.random() * 40),
      spo2: Math.floor(95 + Math.random() * 5)
    };

    this.updateSensorData(mockData);

    wx.showToast({
      title: '使用模拟数据',
      icon: 'none',
      duration: 2000
    });
  },

  // 下拉刷新
  onPullDownRefresh() {
    this.refreshData();
    setTimeout(() => {
      wx.stopPullDownRefresh();
    }, 1000);
  }
})
