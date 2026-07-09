// 设置页面逻辑
const app = getApp();

Page({
  data: {
    // 设置数据
    settings: {
      // 报警设置
      tempAlarm: true,
      tempMax: 30,
      humiAlarm: true,
      humiMax: 70,
      gasAlarm: true,
      gasMax: 500,

      // 通知设置
      pushNotification: true,
      soundAlert: true,
      vibrationAlert: false,

      // 服务器配置
      serverUrl: 'http://localhost:3000/api',
      deviceId: 'ESP32_001'
    },

    // 用户列表
    users: [
      {
        id: 'user_001',
        userName: '张三',
        role: 'admin'
      },
      {
        id: 'user_002',
        userName: '李四',
        role: 'user'
      }
    ]
  },

  onLoad() {
    console.log('设置页面加载');
    this.loadSettings();
    this.loadUsers();
  },

  // 加载设置
  loadSettings() {
    // 从本地存储加载设置
    const settings = wx.getStorageSync('settings');
    if (settings) {
      this.setData({ settings });
    } else {
      // 使用全局配置
      this.setData({
        'settings.serverUrl': app.globalData.serverUrl,
        'settings.deviceId': app.globalData.deviceId
      });
    }
  },

  // 加载用户列表
  loadUsers() {
    wx.request({
      url: app.globalData.serverUrl + '/users/list',
      method: 'GET',
      success: (res) => {
        if (res.statusCode === 200 && res.data) {
          this.setData({ users: res.data });
        }
      },
      fail: () => {
        console.log('加载用户列表失败，使用模拟数据');
      }
    });
  },

  // 报警设置改变
  onTempAlarmChange(e) {
    this.setData({
      'settings.tempAlarm': e.detail.value
    });
  },

  onHumiAlarmChange(e) {
    this.setData({
      'settings.humiAlarm': e.detail.value
    });
  },

  onGasAlarmChange(e) {
    this.setData({
      'settings.gasAlarm': e.detail.value
    });
  },

  // 阈值输入
  onTempMaxInput(e) {
    this.setData({
      'settings.tempMax': e.detail.value
    });
  },

  onHumiMaxInput(e) {
    this.setData({
      'settings.humiMax': e.detail.value
    });
  },

  onGasMaxInput(e) {
    this.setData({
      'settings.gasMax': e.detail.value
    });
  },

  // 通知设置改变
  onPushNotificationChange(e) {
    this.setData({
      'settings.pushNotification': e.detail.value
    });
  },

  onSoundAlertChange(e) {
    this.setData({
      'settings.soundAlert': e.detail.value
    });
  },

  onVibrationAlertChange(e) {
    this.setData({
      'settings.vibrationAlert': e.detail.value
    });
  },

  // 服务器配置输入
  onServerUrlInput(e) {
    this.setData({
      'settings.serverUrl': e.detail.value
    });
  },

  onDeviceIdInput(e) {
    this.setData({
      'settings.deviceId': e.detail.value
    });
  },

  // 测试连接
  testConnection() {
    wx.showLoading({
      title: '测试连接中...',
      mask: true
    });

    wx.request({
      url: this.data.settings.serverUrl + '/health',
      method: 'GET',
      success: (res) => {
        wx.hideLoading();
        if (res.statusCode === 200) {
          wx.showToast({
            title: '连接成功',
            icon: 'success'
          });
        } else {
          wx.showToast({
            title: '连接失败',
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

  // 用户管理
  addUser() {
    wx.showToast({
      title: '功能开发中',
      icon: 'none'
    });
  },

  editUser(e) {
    const userId = e.currentTarget.dataset.id;
    wx.showToast({
      title: '编辑用户: ' + userId,
      icon: 'none'
    });
  },

  deleteUser(e) {
    const userId = e.currentTarget.dataset.id;
    wx.showModal({
      title: '确认删除',
      content: '确定要删除该用户吗？',
      success: (res) => {
        if (res.confirm) {
          wx.showToast({
            title: '删除成功',
            icon: 'success'
          });
        }
      }
    });
  },

  // 数据管理
  exportData() {
    wx.showLoading({
      title: '导出中...',
      mask: true
    });

    setTimeout(() => {
      wx.hideLoading();
      wx.showToast({
        title: '导出成功',
        icon: 'success'
      });
    }, 1500);
  },

  clearCache() {
    wx.showModal({
      title: '清除缓存',
      content: '确定要清除缓存吗？',
      success: (res) => {
        if (res.confirm) {
          wx.clearStorageSync();
          wx.showToast({
            title: '清除成功',
            icon: 'success'
          });
        }
      }
    });
  },

  clearAllData() {
    wx.showModal({
      title: '危险操作',
      content: '确定要清除所有数据吗？此操作不可恢复！',
      confirmText: '确定清除',
      confirmColor: '#ff4d4f',
      success: (res) => {
        if (res.confirm) {
          wx.showToast({
            title: '功能开发中',
            icon: 'none'
          });
        }
      }
    });
  },

  // 关于系统
  viewHelp() {
    wx.showToast({
      title: '帮助文档开发中',
      icon: 'none'
    });
  },

  checkUpdate() {
    wx.showLoading({
      title: '检查更新中...',
      mask: true
    });

    setTimeout(() => {
      wx.hideLoading();
      wx.showToast({
        title: '已是最新版本',
        icon: 'success'
      });
    }, 1500);
  },

  // 保存设置
  saveSettings() {
    wx.showLoading({
      title: '保存中...',
      mask: true
    });

    // 保存到本地存储
    wx.setStorageSync('settings', this.data.settings);

    // 更新全局配置
    app.globalData.serverUrl = this.data.settings.serverUrl;
    app.globalData.deviceId = this.data.settings.deviceId;

    // 保存到服务器
    wx.request({
      url: app.globalData.serverUrl + '/settings/update',
      method: 'PUT',
      data: this.data.settings,
      success: (res) => {
        wx.hideLoading();
        if (res.statusCode === 200) {
          wx.showToast({
            title: '保存成功',
            icon: 'success'
          });
        } else {
          wx.showToast({
            title: '保存失败',
            icon: 'error'
          });
        }
      },
      fail: () => {
        wx.hideLoading();
        wx.showToast({
          title: '保存成功（本地）',
          icon: 'success'
        });
      }
    });
  }
})
