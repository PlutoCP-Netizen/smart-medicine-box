/**
 * =========================================================================
 *  微信小程序 - 智能药箱访问记录查看
 * =========================================================================
 *  实时显示访问者姓名和验证记录
 * -------------------------------------------------------------------------
 *  作者：幽浮喵
 *  日期：2026-01-27
 * =========================================================================
 */

// pages/index/index.js
Page({
  data: {
    esp32Ip: '192.168.1.100',  // ESP32的IP地址（需要修改）
    records: [],
    loading: false,
    connected: false,
    latestUser: '',
    latestTime: ''
  },

  onLoad() {
    // 页面加载时获取记录
    this.getRecords();

    // 每5秒自动刷新
    this.timer = setInterval(() => {
      this.getLatestRecord();
    }, 5000);
  },

  onUnload() {
    // 页面卸载时清除定时器
    if (this.timer) {
      clearInterval(this.timer);
    }
  },

  /**
   * 设置ESP32 IP地址
   */
  setIpAddress(e) {
    this.setData({
      esp32Ip: e.detail.value
    });
    wx.setStorageSync('esp32_ip', e.detail.value);
  },

  /**
   * 获取所有访问记录
   */
  getRecords() {
    this.setData({ loading: true });

    wx.request({
      url: `http://${this.data.esp32Ip}/api/records`,
      method: 'GET',
      success: (res) => {
        if (res.statusCode === 200 && res.data.records) {
          this.setData({
            records: res.data.records.reverse(), // 最新的在前面
            connected: true,
            loading: false
          });
        }
      },
      fail: (err) => {
        wx.showToast({
          title: '连接失败',
          icon: 'none'
        });
        this.setData({
          connected: false,
          loading: false
        });
      }
    });
  },

  /**
   * 获取最新访问记录
   */
  getLatestRecord() {
    wx.request({
      url: `http://${this.data.esp32Ip}/api/latest`,
      method: 'GET',
      success: (res) => {
        if (res.statusCode === 200 && res.data.userName) {
          const record = res.data;

          // 更新最新访问者信息
          this.setData({
            latestUser: record.userName,
            latestTime: this.formatTime(record.timestamp),
            connected: true
          });

          // 如果是新记录，显示通知
          if (this.data.records.length === 0 ||
              this.data.records[0].timestamp !== record.timestamp) {
            this.showAccessNotification(record);
            this.getRecords(); // 刷新列表
          }
        }
      },
      fail: () => {
        this.setData({ connected: false });
      }
    });
  },

  /**
   * 显示访问通知
   */
  showAccessNotification(record) {
    if (record.success) {
      wx.showToast({
        title: `${record.userName} 已开箱`,
        icon: 'success',
        duration: 3000
      });

      // 发送微信通知（需要配置服务器）
      // this.sendWechatNotification(record);
    } else {
      wx.showToast({
        title: '验证失败',
        icon: 'error',
        duration: 2000
      });
    }
  },

  /**
   * 清空记录
   */
  clearRecords() {
    wx.showModal({
      title: '确认清空',
      content: '确定要清空所有访问记录吗？',
      success: (res) => {
        if (res.confirm) {
          wx.request({
            url: `http://${this.data.esp32Ip}/api/clear`,
            method: 'GET',
            success: () => {
              wx.showToast({
                title: '已清空',
                icon: 'success'
              });
              this.setData({ records: [] });
            }
          });
        }
      }
    });
  },

  /**
   * 手动刷新
   */
  onRefresh() {
    this.getRecords();
  },

  /**
   * 格式化时间戳
   */
  formatTime(timestamp) {
    const date = new Date(timestamp * 1000);
    const year = date.getFullYear();
    const month = String(date.getMonth() + 1).padStart(2, '0');
    const day = String(date.getDate()).padStart(2, '0');
    const hour = String(date.getHours()).padStart(2, '0');
    const minute = String(date.getMinutes()).padStart(2, '0');
    const second = String(date.getSeconds()).padStart(2, '0');

    return `${year}-${month}-${day} ${hour}:${minute}:${second}`;
  }
});
