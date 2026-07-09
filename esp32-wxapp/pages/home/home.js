// 首页概览逻辑
const app = getApp();

Page({
  data: {
    // 系统状态
    systemStatus: {
      online: false,
      wifi: false,
      battery: 100,
      uptime: '0小时'
    },

    // 环境数据
    envData: {
      temperature: 0,
      humidity: 0,
      gas: 0,
      tempStatus: 'normal',
      humiStatus: 'normal',
      gasStatus: 'normal'
    },

    // 最近使用记录
    recentRecords: [],

    // 异常提醒
    alerts: [],

    // 更新时间
    updateTime: '--:--:--'
  },

  onLoad() {
    console.log('首页加载');
    this.refreshData();

    // 每10秒自动刷新一次
    this.timer = setInterval(() => {
      this.refreshData();
    }, 10000);
  },

  onUnload() {
    // 页面卸载时清除定时器
    if (this.timer) {
      clearInterval(this.timer);
    }
  },

  // 刷新数据
  refreshData() {
    this.loadSystemStatus();
    this.loadEnvData();
    this.loadRecentRecords();
    this.checkAlerts();
  },

  // 加载系统状态
  loadSystemStatus() {
    wx.request({
      url: app.globalData.serverUrl + '/sensor/latest',
      method: 'GET',
      success: (res) => {
        if (res.statusCode === 200) {
          this.setData({
            'systemStatus.online': true,
            'systemStatus.wifi': true
          });
        }
      },
      fail: () => {
        this.setData({
          'systemStatus.online': false,
          'systemStatus.wifi': false
        });
      }
    });
  },

  // 加载环境数据
  loadEnvData() {
    wx.request({
      url: app.globalData.serverUrl + '/sensor/latest',
      method: 'GET',
      success: (res) => {
        if (res.statusCode === 200 && res.data) {
          const data = res.data;

          // 判断温度状态
          let tempStatus = 'normal';
          if (data.temperature > 30) tempStatus = 'danger';
          else if (data.temperature > 25) tempStatus = 'warning';

          // 判断湿度状态
          let humiStatus = 'normal';
          if (data.humidity > 70) humiStatus = 'danger';
          else if (data.humidity > 60) humiStatus = 'warning';

          // 判断气体状态
          let gasStatus = 'normal';
          if (data.gas > 500) gasStatus = 'danger';
          else if (data.gas > 400) gasStatus = 'warning';

          this.setData({
            envData: {
              temperature: data.temperature || 0,
              humidity: data.humidity || 0,
              gas: data.gas || 0,
              tempStatus: tempStatus,
              humiStatus: humiStatus,
              gasStatus: gasStatus
            }
          });

          this.updateTime();
        }
      },
      fail: () => {
        // 使用模拟数据
        this.useMockEnvData();
      }
    });
  },

  // 加载最近使用记录
  loadRecentRecords() {
    wx.request({
      url: app.globalData.serverUrl + '/records/list',
      method: 'GET',
      data: {
        limit: 3
      },
      success: (res) => {
        if (res.statusCode === 200 && res.data) {
          this.setData({
            recentRecords: res.data
          });
        }
      },
      fail: () => {
        // 使用模拟数据
        this.useMockRecords();
      }
    });
  },

  // 检查异常提醒
  checkAlerts() {
    const alerts = [];
    const env = this.data.envData;

    if (env.tempStatus === 'danger') {
      alerts.push({
        id: 'temp_danger',
        level: 'danger',
        message: `温度过高 (${env.temperature}°C)，请注意药品保存`
      });
    } else if (env.tempStatus === 'warning') {
      alerts.push({
        id: 'temp_warning',
        level: 'warning',
        message: `温度偏高 (${env.temperature}°C)，建议降温`
      });
    }

    if (env.humiStatus === 'danger') {
      alerts.push({
        id: 'humi_danger',
        level: 'danger',
        message: `湿度过高 (${env.humidity}%)，可能影响药品质量`
      });
    } else if (env.humiStatus === 'warning') {
      alerts.push({
        id: 'humi_warning',
        level: 'warning',
        message: `湿度偏高 (${env.humidity}%)，建议除湿`
      });
    }

    if (env.gasStatus === 'danger') {
      alerts.push({
        id: 'gas_danger',
        level: 'danger',
        message: `气体浓度异常 (${env.gas}ppm)，请检查药箱`
      });
    } else if (env.gasStatus === 'warning') {
      alerts.push({
        id: 'gas_warning',
        level: 'warning',
        message: `气体浓度偏高 (${env.gas}ppm)，建议通风`
      });
    }

    this.setData({ alerts });
  },

  // 使用模拟环境数据
  useMockEnvData() {
    const mockData = {
      temperature: (20 + Math.random() * 10).toFixed(1),
      humidity: (50 + Math.random() * 20).toFixed(0),
      gas: Math.floor(200 + Math.random() * 200),
      tempStatus: 'normal',
      humiStatus: 'normal',
      gasStatus: 'normal'
    };

    this.setData({ envData: mockData });
    this.updateTime();
  },

  // 使用模拟使用记录
  useMockRecords() {
    const mockRecords = [
      {
        id: '1',
        userName: '张三',
        authType: 'fingerprint',
        time: '今天 10:30'
      },
      {
        id: '2',
        userName: '李四',
        authType: 'nfc',
        time: '今天 09:15'
      },
      {
        id: '3',
        userName: '王五',
        authType: 'fingerprint',
        time: '昨天 18:20'
      }
    ];

    this.setData({ recentRecords: mockRecords });
  },

  // 更新时间
  updateTime() {
    const now = new Date();
    const timeStr = `${now.getHours().toString().padStart(2, '0')}:${now.getMinutes().toString().padStart(2, '0')}:${now.getSeconds().toString().padStart(2, '0')}`;
    this.setData({ updateTime: timeStr });
  },

  // 跳转到监测页面
  goToMonitor() {
    wx.switchTab({
      url: '/pages/monitor/monitor'
    });
  },

  // 跳转到记录页面
  goToRecords() {
    wx.switchTab({
      url: '/pages/records/records'
    });
  },

  // 跳转到历史页面
  goToHistory() {
    wx.switchTab({
      url: '/pages/history/history'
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
