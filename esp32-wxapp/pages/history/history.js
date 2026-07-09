// 历史数据页面逻辑
const app = getApp();

Page({
  data: {
    currentType: 'temperature', // 当前显示的数据类型
    maxValue: 0,
    avgValue: 0,
    minValue: 0,
    historyData: []
  },

  onLoad() {
    console.log('历史数据页面加载');
    this.loadHistoryData();
  },

  // 切换数据类型
  switchType(e) {
    const type = e.currentTarget.dataset.type;
    this.setData({
      currentType: type
    });
    this.loadHistoryData();
    this.drawChart();
  },

  // 加载历史数据
  loadHistoryData() {
    wx.showLoading({
      title: '加载中...',
      mask: true
    });

    // 方式1：从服务器获取历史数据
    wx.request({
      url: app.globalData.serverUrl + '/sensor/history',
      method: 'GET',
      data: {
        type: this.data.currentType,
        limit: 20
      },
      success: (res) => {
        if (res.statusCode === 200 && res.data) {
          this.processHistoryData(res.data);
        }
      },
      fail: (err) => {
        console.error('获取历史数据失败:', err);
        // 失败时使用模拟数据
        this.useMockHistoryData();
      },
      complete: () => {
        wx.hideLoading();
      }
    });
  },

  // 处理历史数据
  processHistoryData(data) {
    if (!data || data.length === 0) {
      this.useMockHistoryData();
      return;
    }

    // 计算统计值
    const values = data.map(item => parseFloat(item.value));
    const max = Math.max(...values);
    const min = Math.min(...values);
    const avg = (values.reduce((a, b) => a + b, 0) / values.length).toFixed(1);

    // 格式化单位
    let unit = '';
    if (this.data.currentType === 'temperature') unit = '°C';
    else if (this.data.currentType === 'humidity') unit = '%';
    else if (this.data.currentType === 'gas') unit = 'ppm';

    this.setData({
      maxValue: max.toFixed(1) + unit,
      avgValue: avg + unit,
      minValue: min.toFixed(1) + unit,
      historyData: data
    });

    this.drawChart();
  },

  // 使用模拟历史数据（测试用）
  useMockHistoryData() {
    const mockData = [];
    const now = new Date();

    for (let i = 19; i >= 0; i--) {
      const time = new Date(now.getTime() - i * 5 * 60 * 1000); // 每5分钟一条
      const timeStr = `${time.getHours().toString().padStart(2, '0')}:${time.getMinutes().toString().padStart(2, '0')}`;

      let value, unit;
      if (this.data.currentType === 'temperature') {
        value = (20 + Math.random() * 10).toFixed(1);
        unit = '°C';
      } else if (this.data.currentType === 'humidity') {
        value = (50 + Math.random() * 20).toFixed(0);
        unit = '%';
      } else {
        value = Math.floor(200 + Math.random() * 200);
        unit = 'ppm';
      }

      mockData.push({
        time: timeStr,
        value: value + unit
      });
    }

    this.processHistoryData(mockData);

    wx.showToast({
      title: '使用模拟数据',
      icon: 'none',
      duration: 2000
    });
  },

  // 绘制图表
  drawChart() {
    const ctx = wx.createCanvasContext('dataChart');
    const data = this.data.historyData;

    if (!data || data.length === 0) return;

    // 获取画布尺寸（需要转换rpx到px）
    const query = wx.createSelectorQuery();
    query.select('.chart-canvas').boundingClientRect();
    query.exec((res) => {
      if (!res || !res[0]) return;

      const width = res[0].width;
      const height = res[0].height;
      const padding = 40;
      const chartWidth = width - padding * 2;
      const chartHeight = height - padding * 2;

      // 提取数值（去掉单位）
      const values = data.map(item => parseFloat(item.value));
      const maxVal = Math.max(...values);
      const minVal = Math.min(...values);
      const range = maxVal - minVal || 1;

      // 绘制背景
      ctx.setFillStyle('#f5f5f5');
      ctx.fillRect(0, 0, width, height);

      // 绘制网格线
      ctx.setStrokeStyle('#e0e0e0');
      ctx.setLineWidth(1);
      for (let i = 0; i <= 4; i++) {
        const y = padding + (chartHeight / 4) * i;
        ctx.beginPath();
        ctx.moveTo(padding, y);
        ctx.lineTo(width - padding, y);
        ctx.stroke();
      }

      // 绘制折线
      ctx.setStrokeStyle('#1890ff');
      ctx.setLineWidth(3);
      ctx.beginPath();

      values.forEach((val, index) => {
        const x = padding + (chartWidth / (values.length - 1)) * index;
        const y = padding + chartHeight - ((val - minVal) / range) * chartHeight;

        if (index === 0) {
          ctx.moveTo(x, y);
        } else {
          ctx.lineTo(x, y);
        }
      });

      ctx.stroke();

      // 绘制数据点
      ctx.setFillStyle('#1890ff');
      values.forEach((val, index) => {
        const x = padding + (chartWidth / (values.length - 1)) * index;
        const y = padding + chartHeight - ((val - minVal) / range) * chartHeight;

        ctx.beginPath();
        ctx.arc(x, y, 4, 0, 2 * Math.PI);
        ctx.fill();
      });

      ctx.draw();
    });
  },

  // 下拉刷新
  onPullDownRefresh() {
    this.loadHistoryData();
    setTimeout(() => {
      wx.stopPullDownRefresh();
    }, 1000);
  }
})
