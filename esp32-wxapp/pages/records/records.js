// 使用记录页面逻辑
const app = getApp();

Page({
  data: {
    // 统计数据
    stats: {
      today: 0,
      week: 0,
      total: 0
    },

    // 筛选条件
    filterTypes: ['全部记录', '指纹开箱', 'NFC开箱', '人脸开箱'],
    filterTypeIndex: 0,
    filterDate: '',

    // 记录列表
    records: [],
    page: 1,
    pageSize: 10,
    hasMore: true
  },

  onLoad() {
    console.log('使用记录页面加载');
    this.loadStats();
    this.loadRecords();
  },

  // 加载统计数据
  loadStats() {
    wx.request({
      url: app.globalData.serverUrl + '/records/stats',
      method: 'GET',
      success: (res) => {
        if (res.statusCode === 200 && res.data) {
          this.setData({
            stats: res.data
          });
        }
      },
      fail: () => {
        // 使用模拟数据
        this.setData({
          stats: {
            today: 5,
            week: 23,
            total: 156
          }
        });
      }
    });
  },

  // 加载记录列表
  loadRecords(reset = false) {
    if (reset) {
      this.setData({
        page: 1,
        records: [],
        hasMore: true
      });
    }

    wx.showLoading({
      title: '加载中...',
      mask: true
    });

    // 构建筛选参数
    const params = {
      page: this.data.page,
      pageSize: this.data.pageSize
    };

    // 添加类型筛选
    if (this.data.filterTypeIndex === 1) {
      params.authType = 'fingerprint';
    } else if (this.data.filterTypeIndex === 2) {
      params.authType = 'nfc';
    } else if (this.data.filterTypeIndex === 3) {
      params.authType = 'face';
    }

    // 添加日期筛选
    if (this.data.filterDate) {
      params.date = this.data.filterDate;
    }

    wx.request({
      url: app.globalData.serverUrl + '/records/list',
      method: 'GET',
      data: params,
      success: (res) => {
        if (res.statusCode === 200 && res.data) {
          const newRecords = reset ? res.data : [...this.data.records, ...res.data];
          this.setData({
            records: newRecords,
            hasMore: res.data.length >= this.data.pageSize
          });
        }
      },
      fail: () => {
        // 使用模拟数据
        this.useMockRecords();
      },
      complete: () => {
        wx.hideLoading();
      }
    });
  },

  // 使用模拟数据
  useMockRecords() {
    const mockRecords = [
      {
        id: '1',
        userName: '张三',
        authType: 'fingerprint',
        action: 'open',
        time: '2024-01-29 10:30:15',
        duration: 120,
        location: '家中'
      },
      {
        id: '2',
        userName: '李四',
        authType: 'nfc',
        action: 'open',
        time: '2024-01-29 09:15:30',
        duration: 85,
        location: '家中'
      },
      {
        id: '3',
        userName: '王五',
        authType: 'fingerprint',
        action: 'open',
        time: '2024-01-28 18:20:45',
        duration: 150,
        location: '家中'
      },
      {
        id: '4',
        userName: '赵六',
        authType: 'nfc',
        action: 'open',
        time: '2024-01-28 14:10:20',
        duration: 95,
        location: '家中'
      },
      {
        id: '5',
        userName: '张三',
        authType: 'face',
        action: 'open',
        time: '2024-01-27 20:05:10',
        duration: 110,
        location: '家中'
      }
    ];

    this.setData({
      records: mockRecords,
      hasMore: false
    });

    wx.showToast({
      title: '使用模拟数据',
      icon: 'none',
      duration: 2000
    });
  },

  // 筛选类型改变
  onFilterTypeChange(e) {
    this.setData({
      filterTypeIndex: parseInt(e.detail.value)
    });
    this.loadRecords(true);
  },

  // 筛选日期改变
  onFilterDateChange(e) {
    this.setData({
      filterDate: e.detail.value
    });
    this.loadRecords(true);
  },

  // 加载更多
  loadMore() {
    if (!this.data.hasMore) {
      wx.showToast({
        title: '没有更多了',
        icon: 'none'
      });
      return;
    }

    this.setData({
      page: this.data.page + 1
    });
    this.loadRecords();
  },

  // 导出记录
  exportRecords() {
    wx.showModal({
      title: '导出记录',
      content: '是否导出所有使用记录？',
      success: (res) => {
        if (res.confirm) {
          wx.showLoading({
            title: '导出中...',
            mask: true
          });

          // 调用导出API
          wx.request({
            url: app.globalData.serverUrl + '/records/export',
            method: 'GET',
            success: (res) => {
              wx.hideLoading();
              wx.showToast({
                title: '导出成功',
                icon: 'success'
              });
            },
            fail: () => {
              wx.hideLoading();
              wx.showToast({
                title: '导出失败',
                icon: 'error'
              });
            }
          });
        }
      }
    });
  },

  // 用户管理
  manageUsers() {
    wx.showToast({
      title: '功能开发中',
      icon: 'none'
    });
  },

  // 下拉刷新
  onPullDownRefresh() {
    this.loadStats();
    this.loadRecords(true);
    setTimeout(() => {
      wx.stopPullDownRefresh();
    }, 1000);
  }
})
