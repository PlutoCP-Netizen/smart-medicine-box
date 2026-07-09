// 环境监测页面逻辑
const app = getApp();

Page({
  data: {
    // 连接状态
    connected: false,
    autoRefresh: true,

    // 传感器数据
    temperature: 0,
    humidity: 0,
    gas: 0,

    // 状态
    tempStatus: 'normal',
    humiStatus: 'normal',
    gasStatus: 'normal',

    // 状态文本
    tempStatusText: '正常',
    humiStatusText: '正常',
    gasStatusText: '正常',

    // 趋势
    tempTrend: 'stable',
    humiTrend: 'stable',
    gasTrend: 'stable',

    // 趋势文本
    tempTrendText: '稳定',
    humiTrendText: '稳定',
    gasTrendText: '稳定',

    // 进度条
    tempProgress: 50,
    humiProgress: 50,
    gasProgress: 50,

    // 历史数据（用于趋势判断）
    lastTemperature: 0,
    lastHumidity: 0,
    lastGas: 0,

    // 图表数据
    chartType: 'temperature',
    chartData: [],

    // 更新时间
    updateTime: '--:--:--'
  },

  onLoad() {
    console.log('环境监测页面加载');
    this.refreshData();

    // 每5秒自动刷新一次
    this.timer = setInterval(() => {
      if (this.data.autoRefresh) {
        this.refreshData();
      }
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
    wx.request({
      url: app.globalData.serverUrl + '/sensor/latest',
      method: 'GET',
      success: (res) => {
        if (res.statusCode === 200 && res.data) {
          this.updateSensorData(res.data);
          this.setData({ connected: true });
        }
      },
      fail: (err) => {
        console.error('获取数据失败:', err);
        this.setData({ connected: false });
        // 失败时使用模拟数据
        this.useMockData();
      }
    });

    // 加载图表数据
    this.loadChartData();
  },

  // 更新传感器数据
  updateSensorData(data) {
    // 保存上一次的数据用于趋势判断
    const lastTemp = this.data.temperature;
    const lastHumi = this.data.humidity;
    const lastGas = this.data.gas;

    // 更新数据
    const temperature = parseFloat(data.temperature) || 0;
    const humidity = parseFloat(data.humidity) || 0;
    const gas = parseInt(data.gas) || 0;

    // 判断状态
    const tempStatus = this.getStatus(temperature, 15, 25, 30);
    const humiStatus = this.getStatus(humidity, 40, 60, 70);
    const gasStatus = this.getStatus(gas, 0, 400, 500);

    // 判断趋势
    const tempTrend = this.getTrend(temperature, lastTemp);
    const humiTrend = this.getTrend(humidity, lastHumi);
    const gasTrend = this.getTrend(gas, lastGas);

    // 计算进度条
    const tempProgress = this.getProgress(temperature, 0, 40);
    const humiProgress = this.getProgress(humidity, 0, 100);
    const gasProgress = this.getProgress(gas, 0, 1000);

    // 更新时间
    const now = new Date();
    const timeStr = `${now.getHours().toString().padStart(2, '0')}:${now.getMinutes().toString().padStart(2, '0')}:${now.getSeconds().toString().padStart(2, '0')}`;

    this.setData({
      temperature: temperature.toFixed(1),
      humidity: humidity.toFixed(0),
      gas: gas,

      tempStatus: tempStatus,
      humiStatus: humiStatus,
      gasStatus: gasStatus,

      tempStatusText: this.getStatusText(tempStatus),
      humiStatusText: this.getStatusText(humiStatus),
      gasStatusText: this.getStatusText(gasStatus),

      tempTrend: tempTrend,
      humiTrend: humiTrend,
      gasTrend: gasTrend,

      tempTrendText: this.getTrendText(tempTrend),
      humiTrendText: this.getTrendText(humiTrend),
      gasTrendText: this.getTrendText(gasTrend),

      tempProgress: tempProgress,
      humiProgress: humiProgress,
      gasProgress: gasProgress,

      updateTime: timeStr
    });
  },

  // 获取状态
  getStatus(value, min, max, danger) {
    if (value < min || value > danger) return 'danger';
    if (value > max) return 'warning';
    return 'normal';
  },

  // 获取状态文本
  getStatusText(status) {
    const statusMap = {
      'normal': '正常',
      'warning': '偏高',
      'danger': '异常'
    };
    return statusMap[status] || '未知';
  },

  // 获取趋势
  getTrend(current, last) {
    if (last === 0) return 'stable';
    const diff = current - last;
    if (Math.abs(diff) < 0.5) return 'stable';
    return diff > 0 ? 'up' : 'down';
  },

  // 获取趋势文本
  getTrendText(trend) {
    const trendMap = {
      'up': '上升',
      'down': '下降',
      'stable': '稳定'
    };
    return trendMap[trend] || '稳定';
  },

  // 获取进度条百分比
  getProgress(value, min, max) {
    const progress = ((value - min) / (max - min)) * 100;
    return Math.max(0, Math.min(100, progress));
  },

  // 使用模拟数据
  useMockData() {
    const mockData = {
      temperature: (20 + Math.random() * 10).toFixed(1),
      humidity: (50 + Math.random() * 20).toFixed(0),
      gas: Math.floor(200 + Math.random() * 200)
    };

    this.updateSensorData(mockData);

    wx.showToast({
      title: '使用模拟数据',
      icon: 'none',
      duration: 2000
    });
  },

  // 加载图表数据
  loadChartData() {
    wx.request({
      url: app.globalData.serverUrl + '/sensor/history',
      method: 'GET',
      data: {
        type: this.data.chartType,
        limit: 20
      },
      success: (res) => {
        if (res.statusCode === 200 && res.data) {
          this.setData({ chartData: res.data });
          this.drawChart();
        }
      },
      fail: () => {
        // 使用模拟数据
        this.useMockChartData();
      }
    });
  },

  // 使用模拟图表数据
  useMockChartData() {
    const mockData = [];
    const now = new Date();

    for (let i = 19; i >= 0; i--) {
      const time = new Date(now.getTime() - i * 3 * 60 * 1000); // 每3分钟一条
      const timeStr = `${time.getHours().toString().padStart(2, '0')}:${time.getMinutes().toString().padStart(2, '0')}`;

      let value;
      if (this.data.chartType === 'temperature') {
        value = 20 + Math.random() * 10;
      } else if (this.data.chartType === 'humidity') {
        value = 50 + Math.random() * 20;
      } else {
        value = 200 + Math.random() * 200;
      }

      mockData.push({
        time: timeStr,
        value: value
      });
    }

    this.setData({ chartData: mockData });
    this.drawChart();
  },

  // 绘制图表
  drawChart() {
    const ctx = wx.createCanvasContext('realtimeChart');
    const data = this.data.chartData;

    if (!data || data.length === 0) return;

    const query = wx.createSelectorQuery();
    query.select('.chart-canvas').boundingClientRect();
    query.exec((res) => {
      if (!res || !res[0]) return;

      const width = res[0].width;
      const height = res[0].height;
      const padding = 40;
      const chartWidth = width - padding * 2;
      const chartHeight = height - padding * 2;

      // 提取数值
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
      ctx.setStrokeStyle('#4A90E2');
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
      ctx.setFillStyle('#4A90E2');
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

  // 切换图表类型
  switchChart(e) {
    const type = e.currentTarget.dataset.type;
    this.setData({ chartType: type });
    this.loadChartData();
  },

  // 切换自动刷新
  toggleAutoRefresh() {
    this.setData({
      autoRefresh: !this.data.autoRefresh
    });

    wx.showToast({
      title: this.data.autoRefresh ? '已开启自动刷新' : '已关闭自动刷新',
      icon: 'none',
      duration: 1500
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
