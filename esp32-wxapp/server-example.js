// 简单的后端API服务器（Node.js + Express）
// 用于接收ESP32数据并提供给小程序

const express = require('express');
const cors = require('cors');
const app = express();
const port = 3000;

// 中间件
app.use(cors());  // 允许跨域
app.use(express.json());

// 存储传感器数据（实际项目应该用数据库）
let latestData = {
  temperature: 0,
  humidity: 0,
  gas: 0,
  heartRate: 0,
  spo2: 0,
  timestamp: Date.now()
};

// 历史数据（最多保存100条）
let historyData = [];
const MAX_HISTORY = 100;

// ==================== API接口 ====================

// 1. 接收ESP32上传的环境数据
app.post('/api/sensor/upload', (req, res) => {
  const { temperature, humidity, gas } = req.body;

  // 更新最新数据
  latestData.temperature = parseFloat(temperature) || latestData.temperature;
  latestData.humidity = parseFloat(humidity) || latestData.humidity;
  latestData.gas = parseInt(gas) || latestData.gas;
  latestData.timestamp = Date.now();

  // 添加到历史记录
  const now = new Date();
  const timeStr = `${now.getHours().toString().padStart(2, '0')}:${now.getMinutes().toString().padStart(2, '0')}`;

  historyData.push({
    time: timeStr,
    temperature: latestData.temperature,
    humidity: latestData.humidity,
    gas: latestData.gas,
    heartRate: latestData.heartRate,
    spo2: latestData.spo2,
    timestamp: latestData.timestamp
  });

  // 限制历史数据数量
  if (historyData.length > MAX_HISTORY) {
    historyData.shift();
  }

  console.log('Received sensor data:', { temperature, humidity, gas });

  res.json({
    success: true,
    message: 'Data received'
  });
});

// 1.5 接收ESP32上传的健康数据
app.post('/api/health/upload', (req, res) => {
  const { heartRate, spo2 } = req.body;

  // 更新最新数据
  latestData.heartRate = parseInt(heartRate) || latestData.heartRate;
  latestData.spo2 = parseInt(spo2) || latestData.spo2;
  latestData.timestamp = Date.now();

  console.log('Received health data:', { heartRate, spo2 });

  res.json({
    success: true,
    message: 'Health data received'
  });
});

// 2. 小程序获取最新数据
app.get('/api/sensor/latest', (req, res) => {
  res.json(latestData);
});

// 3. 小程序获取历史数据
app.get('/api/sensor/history', (req, res) => {
  const { type, limit } = req.query;
  const limitNum = parseInt(limit) || 20;

  // 根据类型过滤数据
  let filteredData = historyData.slice(-limitNum).map(item => {
    let value, unit;

    if (type === 'temperature') {
      value = item.temperature.toFixed(1);
      unit = '°C';
    } else if (type === 'humidity') {
      value = item.humidity.toFixed(0);
      unit = '%';
    } else if (type === 'gas') {
      value = item.gas;
      unit = 'ppm';
    } else if (type === 'heartRate') {
      value = item.heartRate;
      unit = ' BPM';
    } else if (type === 'spo2') {
      value = item.spo2;
      unit = '%';
    }

    return {
      time: item.time,
      value: value + unit
    };
  });

  res.json(filteredData);
});

// 4. 健康检查
app.get('/api/health', (req, res) => {
  res.json({
    status: 'ok',
    timestamp: Date.now()
  });
});

// 启动服务器
app.listen(port, () => {
  console.log(`Server running at http://localhost:${port}`);
  console.log('API endpoints:');
  console.log('  POST /api/sensor/upload - 接收ESP32数据');
  console.log('  GET  /api/sensor/latest - 获取最新数据');
  console.log('  GET  /api/sensor/history - 获取历史数据');
});
