/**
 * 控制页面
 */
const app = getApp();

Page({
  data: {
    isConnected: false,
    boxStatus: 'closed', // 'open' | 'closed'
    authType: 'fingerprint' // 'fingerprint' | 'nfc'
  },

  onShow() {
    this.checkStatus();
  },

  // 检查连接状态
  checkStatus() {
    wx.request({
      url: `${app.globalData.apiBase}/status`,
      method: 'GET',
      success: (res) => {
        this.setData({
          isConnected: res.data.status === 'online'
        });
      },
      fail: () => {
        this.setData({ isConnected: false });
      }
    });
  },

  // 开门
  openBox() {
    this.sendControl('open', '正在开门...');
  },

  // 关门
  closeBox() {
    this.sendControl('close', '正在关门...');
  },

  // 刷新数据
  refreshData() {
    this.sendControl('refresh', '正在刷新...');
  },

  // 测量心率
  measureHeartRate() {
    wx.showModal({
      title: '测量心率',
      content: '请将手指放在传感器上，然后点击确定',
      success: (res) => {
        if (res.confirm) {
          this.sendControl('measure_hr', '正在测量...');
        }
      }
    });
  },

  // 触发认证
  triggerAuth() {
    wx.showLoading({ title: '等待认证...' });

    wx.request({
      url: `${app.globalData.apiBase}/auth`,
      method: 'POST',
      data: { type: this.data.authType },
      success: (res) => {
        wx.hideLoading();
        if (res.data.status === 'pending') {
          wx.showToast({
            title: this.data.authType === 'fingerprint' ? '请按指纹' : '请刷NFC卡',
            icon: 'none',
            duration: 3000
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

  // 切换认证类型
  switchAuthType(e) {
    this.setData({
      authType: e.currentTarget.dataset.type
    });
  },

  // 发送控制命令
  sendControl(action, loadingText) {
    wx.showLoading({ title: loadingText });

    wx.request({
      url: `${app.globalData.apiBase}/control`,
      method: 'POST',
      data: { action },
      success: (res) => {
        wx.hideLoading();
        if (res.data.status === 'ok') {
          wx.showToast({
            title: '操作成功',
            icon: 'success'
          });

          if (action === 'open') {
            this.setData({ boxStatus: 'open' });
          } else if (action === 'close') {
            this.setData({ boxStatus: 'closed' });
          }
        } else {
          wx.showToast({
            title: '操作失败',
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
  }
});
