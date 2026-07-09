// 改进版后端服务器 - 使用配置文件和数据持久化
const express = require('express');
const cors = require('cors');
const fs = require('fs');
const path = require('path');
const config = require('./config');

const app = express();

// 中间件
app.use(cors(config.cors.enabled ? { origin: config.cors.origin } : {}));
app.use(express.json());
app.use(express.static('public'));  // 静态文件服务

// 数据文件路径
const DATA_DIR = path.join(__dirname, 'data');
const LATEST_FILE = path.join(DATA_DIR, 'latest.json');
const HISTORY_FILE = path.join(DATA_DIR, 'history.json');
const RECORDS_FILE = path.join(DATA_DIR, 'records.json');
const USERS_FILE = path.join(DATA_DIR, 'users.json');
const SETTINGS_FILE = path.join(DATA_DIR, 'settings.json');

// 确保数据目录存在
if (!fs.existsSync(DATA_DIR)) {
  fs.mkdirSync(DATA_DIR);
}

// 加载数据
let latestData = loadLatestData();
let historyData = loadHistoryData();
let recordsData = loadRecordsData();
let usersData = loadUsersData();
let settingsData = loadSettingsData();

// ==================== 数据持久化函数 ====================

function loadLatestData() {
  try {
    if (fs.existsSync(LATEST_FILE)) {
      const data = fs.readFileSync(LATEST_FILE, 'utf8');
      return JSON.parse(data);
    }
  } catch (err) {
    console.error('加载最新数据失败:', err);
  }
  return {
    temperature: 0,
    humidity: 0,
    gas: 0,
    timestamp: Date.now()
  };
}

function saveLatestData(data) {
  try {
    fs.writeFileSync(LATEST_FILE, JSON.stringify(data, null, 2));
  } catch (err) {
    console.error('保存最新数据失败:', err);
  }
}

function loadHistoryData() {
  try {
    if (fs.existsSync(HISTORY_FILE)) {
      const data = fs.readFileSync(HISTORY_FILE, 'utf8');
      return JSON.parse(data);
    }
  } catch (err) {
    console.error('加载历史数据失败:', err);
  }
  return [];
}

function saveHistoryData(data) {
  try {
    fs.writeFileSync(HISTORY_FILE, JSON.stringify(data, null, 2));
  } catch (err) {
    console.error('保存历史数据失败:', err);
  }
}

function loadRecordsData() {
  try {
    if (fs.existsSync(RECORDS_FILE)) {
      const data = fs.readFileSync(RECORDS_FILE, 'utf8');
      return JSON.parse(data);
    }
  } catch (err) {
    console.error('加载使用记录失败:', err);
  }
  return [];
}

function saveRecordsData(data) {
  try {
    fs.writeFileSync(RECORDS_FILE, JSON.stringify(data, null, 2));
  } catch (err) {
    console.error('保存使用记录失败:', err);
  }
}

function loadUsersData() {
  try {
    if (fs.existsSync(USERS_FILE)) {
      const data = fs.readFileSync(USERS_FILE, 'utf8');
      return JSON.parse(data);
    }
  } catch (err) {
    console.error('加载用户数据失败:', err);
  }
  // 默认用户
  return [
    {
      id: 'user_001',
      userName: '张三',
      fingerprintId: 1,
      nfcId: '04:5A:B2:C3',
      role: 'admin',
      createdAt: new Date().toISOString()
    },
    {
      id: 'user_002',
      userName: '李四',
      fingerprintId: 2,
      nfcId: '04:6B:C3:D4',
      role: 'user',
      createdAt: new Date().toISOString()
    }
  ];
}

function saveUsersData(data) {
  try {
    fs.writeFileSync(USERS_FILE, JSON.stringify(data, null, 2));
  } catch (err) {
    console.error('保存用户数据失败:', err);
  }
}

function loadSettingsData() {
  try {
    if (fs.existsSync(SETTINGS_FILE)) {
      const data = fs.readFileSync(SETTINGS_FILE, 'utf8');
      return JSON.parse(data);
    }
  } catch (err) {
    console.error('加载设置数据失败:', err);
  }
  // 默认设置
  return {
    tempAlarm: true,
    tempMax: 30,
    humiAlarm: true,
    humiMax: 70,
    gasAlarm: true,
    gasMax: 500,
    pushNotification: true,
    soundAlert: true,
    vibrationAlert: false
  };
}

function saveSettingsData(data) {
  try {
    fs.writeFileSync(SETTINGS_FILE, JSON.stringify(data, null, 2));
  } catch (err) {
    console.error('保存设置数据失败:', err);
  }
}

// ==================== 数据验证函数 ====================

function validateSensorData(data) {
  const { temperature, humidity, gas } = data;
  const errors = [];

  // 验证温度
  if (temperature < config.validation.temperature.min ||
      temperature > config.validation.temperature.max) {
    errors.push(`温度超出范围 (${config.validation.temperature.min}~${config.validation.temperature.max})`);
  }

  // 验证湿度
  if (humidity < config.validation.humidity.min ||
      humidity > config.validation.humidity.max) {
    errors.push(`湿度超出范围 (${config.validation.humidity.min}~${config.validation.humidity.max})`);
  }

  // 验证气体浓度
  if (gas < config.validation.gas.min ||
      gas > config.validation.gas.max) {
    errors.push(`气体浓度超出范围 (${config.validation.gas.min}~${config.validation.gas.max})`);
  }

  return {
    valid: errors.length === 0,
    errors: errors
  };
}

// ==================== 日志函数 ====================

function log(level, message, data = null) {
  if (!config.logging.enabled) return;

  const levels = ['debug', 'info', 'warn', 'error'];
  const currentLevelIndex = levels.indexOf(config.logging.level);
  const messageLevelIndex = levels.indexOf(level);

  if (messageLevelIndex >= currentLevelIndex) {
    const timestamp = new Date().toISOString();
    const logMessage = `[${timestamp}] [${level.toUpperCase()}] ${message}`;
    console.log(logMessage);
    if (data) {
      console.log(JSON.stringify(data, null, 2));
    }
  }
}

// ==================== API接口 ====================

// 1. 接收ESP32上传的数据
app.post('/api/sensor/upload', (req, res) => {
  const { temperature, humidity, gas } = req.body;

  // 数据验证
  const validation = validateSensorData({ temperature, humidity, gas });
  if (!validation.valid) {
    log('warn', '数据验证失败', validation.errors);
    return res.status(400).json({
      success: false,
      message: '数据验证失败',
      errors: validation.errors
    });
  }

  // 更新最新数据
  latestData = {
    temperature: parseFloat(temperature),
    humidity: parseFloat(humidity),
    gas: parseInt(gas),
    timestamp: Date.now()
  };

  // 保存最新数据
  saveLatestData(latestData);

  // 添加到历史记录
  const now = new Date();
  const timeStr = `${now.getHours().toString().padStart(2, '0')}:${now.getMinutes().toString().padStart(2, '0')}`;

  historyData.push({
    time: timeStr,
    temperature: latestData.temperature,
    humidity: latestData.humidity,
    gas: latestData.gas,
    timestamp: latestData.timestamp
  });

  // 限制历史数据数量
  if (historyData.length > config.storage.maxHistoryRecords) {
    historyData.shift();
  }

  // 保存历史数据
  saveHistoryData(historyData);

  log('info', '接收到传感器数据', latestData);

  res.json({
    success: true,
    message: 'Data received',
    data: latestData
  });
});

// 2. 小程序获取最新数据
app.get('/api/sensor/latest', (req, res) => {
  log('debug', '获取最新数据');
  res.json(latestData);
});

// 3. 小程序获取历史数据
app.get('/api/sensor/history', (req, res) => {
  const { type, limit } = req.query;
  const limitNum = parseInt(limit) || 20;

  log('debug', `获取历史数据: type=${type}, limit=${limitNum}`);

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
    } else {
      // 如果没有指定类型，返回所有数据
      return {
        time: item.time,
        temperature: item.temperature,
        humidity: item.humidity,
        gas: item.gas
      };
    }

    return {
      time: item.time,
      value: value + unit
    };
  });

  res.json(filteredData);
});

// 4. 获取统计信息
app.get('/api/sensor/stats', (req, res) => {
  const { type } = req.query;

  if (historyData.length === 0) {
    return res.json({
      max: 0,
      min: 0,
      avg: 0,
      count: 0
    });
  }

  let values;
  if (type === 'temperature') {
    values = historyData.map(item => item.temperature);
  } else if (type === 'humidity') {
    values = historyData.map(item => item.humidity);
  } else if (type === 'gas') {
    values = historyData.map(item => item.gas);
  } else {
    return res.status(400).json({ error: 'Invalid type' });
  }

  const max = Math.max(...values);
  const min = Math.min(...values);
  const avg = values.reduce((a, b) => a + b, 0) / values.length;

  res.json({
    max: max.toFixed(1),
    min: min.toFixed(1),
    avg: avg.toFixed(1),
    count: values.length
  });
});

// 5. 清除历史数据
app.delete('/api/sensor/history', (req, res) => {
  historyData = [];
  saveHistoryData(historyData);
  log('info', '历史数据已清除');
  res.json({
    success: true,
    message: 'History cleared'
  });
});

// 6. 健康检查
app.get('/api/health', (req, res) => {
  res.json({
    status: 'ok',
    timestamp: Date.now(),
    uptime: process.uptime(),
    dataCount: historyData.length
  });
});

// 7. 获取系统信息
app.get('/api/info', (req, res) => {
  res.json({
    version: '1.0.0',
    config: {
      maxHistoryRecords: config.storage.maxHistoryRecords,
      port: config.server.port
    },
    stats: {
      historyCount: historyData.length,
      latestUpdate: latestData.timestamp
    }
  });
});

// ==================== 使用记录相关API ====================

// 8. 上传使用记录
app.post('/api/records/upload', (req, res) => {
  const { userId, userName, authType, action, fingerprintId, nfcId } = req.body;

  // 生成记录ID
  const recordId = `record_${Date.now()}`;

  // 创建记录
  const record = {
    id: recordId,
    userId: userId || 'unknown',
    userName: userName || '未知用户',
    authType: authType || 'fingerprint',
    action: action || 'open',
    fingerprintId: fingerprintId || null,
    nfcId: nfcId || null,
    timestamp: Date.now(),
    time: new Date().toLocaleString('zh-CN', {
      year: 'numeric',
      month: '2-digit',
      day: '2-digit',
      hour: '2-digit',
      minute: '2-digit',
      second: '2-digit',
      hour12: false
    }),
    location: '家中'
  };

  // 添加到记录列表
  recordsData.push(record);

  // 限制记录数量（保留最近1000条）
  if (recordsData.length > 1000) {
    recordsData.shift();
  }

  // 保存记录
  saveRecordsData(recordsData);

  log('info', '接收到使用记录', record);

  res.json({
    success: true,
    message: 'Record saved',
    data: record
  });
});

// 9. 获取使用记录列表
app.get('/api/records/list', (req, res) => {
  const { page, pageSize, authType, date, userId, limit } = req.query;

  let filteredRecords = [...recordsData];

  // 按认证方式筛选
  if (authType) {
    filteredRecords = filteredRecords.filter(r => r.authType === authType);
  }

  // 按日期筛选
  if (date) {
    filteredRecords = filteredRecords.filter(r => r.time.startsWith(date));
  }

  // 按用户筛选
  if (userId) {
    filteredRecords = filteredRecords.filter(r => r.userId === userId);
  }

  // 倒序排列（最新的在前）
  filteredRecords.reverse();

  // 分页或限制数量
  if (limit) {
    const limitNum = parseInt(limit);
    filteredRecords = filteredRecords.slice(0, limitNum);
  } else if (page && pageSize) {
    const pageNum = parseInt(page);
    const pageSizeNum = parseInt(pageSize);
    const start = (pageNum - 1) * pageSizeNum;
    const end = start + pageSizeNum;
    filteredRecords = filteredRecords.slice(start, end);
  }

  log('debug', `获取使用记录: ${filteredRecords.length}条`);

  res.json(filteredRecords);
});

// 10. 获取使用统计
app.get('/api/records/stats', (req, res) => {
  const now = new Date();
  const today = now.toLocaleDateString('zh-CN');

  // 计算本周开始日期
  const weekStart = new Date(now);
  weekStart.setDate(now.getDate() - now.getDay());
  const weekStartStr = weekStart.toLocaleDateString('zh-CN');

  // 统计今日使用次数
  const todayCount = recordsData.filter(r => r.time.startsWith(today.replace(/\//g, '-'))).length;

  // 统计本周使用次数
  const weekCount = recordsData.filter(r => {
    const recordDate = new Date(r.timestamp);
    return recordDate >= weekStart;
  }).length;

  // 总计使用次数
  const totalCount = recordsData.length;

  res.json({
    today: todayCount,
    week: weekCount,
    total: totalCount
  });
});

// 11. 导出使用记录
app.get('/api/records/export', (req, res) => {
  // 简单返回JSON格式，实际可以生成Excel
  res.setHeader('Content-Type', 'application/json');
  res.setHeader('Content-Disposition', 'attachment; filename=records.json');
  res.json(recordsData);
});

// ==================== 用户管理相关API ====================

// 12. 获取用户列表
app.get('/api/users/list', (req, res) => {
  log('debug', '获取用户列表');
  res.json(usersData);
});

// 13. 添加用户
app.post('/api/users/add', (req, res) => {
  const { userName, fingerprintId, nfcId, role } = req.body;

  const userId = `user_${Date.now()}`;
  const user = {
    id: userId,
    userName: userName,
    fingerprintId: fingerprintId || null,
    nfcId: nfcId || null,
    role: role || 'user',
    createdAt: new Date().toISOString()
  };

  usersData.push(user);
  saveUsersData(usersData);

  log('info', '添加用户', user);

  res.json({
    success: true,
    message: 'User added',
    data: user
  });
});

// 14. 更新用户
app.put('/api/users/update/:id', (req, res) => {
  const userId = req.params.id;
  const { userName, fingerprintId, nfcId, role } = req.body;

  const userIndex = usersData.findIndex(u => u.id === userId);
  if (userIndex === -1) {
    return res.status(404).json({
      success: false,
      message: 'User not found'
    });
  }

  // 更新用户信息
  if (userName) usersData[userIndex].userName = userName;
  if (fingerprintId !== undefined) usersData[userIndex].fingerprintId = fingerprintId;
  if (nfcId !== undefined) usersData[userIndex].nfcId = nfcId;
  if (role) usersData[userIndex].role = role;

  saveUsersData(usersData);

  log('info', '更新用户', usersData[userIndex]);

  res.json({
    success: true,
    message: 'User updated',
    data: usersData[userIndex]
  });
});

// 15. 删除用户
app.delete('/api/users/delete/:id', (req, res) => {
  const userId = req.params.id;

  const userIndex = usersData.findIndex(u => u.id === userId);
  if (userIndex === -1) {
    return res.status(404).json({
      success: false,
      message: 'User not found'
    });
  }

  const deletedUser = usersData.splice(userIndex, 1)[0];
  saveUsersData(usersData);

  log('info', '删除用户', deletedUser);

  res.json({
    success: true,
    message: 'User deleted',
    data: deletedUser
  });
});

// ==================== 设置相关API ====================

// 16. 获取系统设置
app.get('/api/settings/get', (req, res) => {
  log('debug', '获取系统设置');
  res.json(settingsData);
});

// 17. 更新系统设置
app.put('/api/settings/update', (req, res) => {
  const newSettings = req.body;

  // 更新设置
  settingsData = { ...settingsData, ...newSettings };
  saveSettingsData(settingsData);

  log('info', '更新系统设置', settingsData);

  res.json({
    success: true,
    message: 'Settings updated',
    data: settingsData
  });
});

// ==================== 错误处理 ====================

app.use((err, req, res, next) => {
  log('error', '服务器错误', err);
  res.status(500).json({
    success: false,
    message: 'Internal server error',
    error: err.message
  });
});

// ==================== 启动服务器 ====================

app.listen(config.server.port, () => {
  console.log('========================================');
  console.log('  ESP32环境监测系统 - 后端服务器');
  console.log('========================================');
  console.log(`服务器地址: http://${config.server.host}:${config.server.port}`);
  console.log('');
  console.log('API接口:');
  console.log('  环境监测:');
  console.log('    POST   /api/sensor/upload   - 接收ESP32数据');
  console.log('    GET    /api/sensor/latest   - 获取最新数据');
  console.log('    GET    /api/sensor/history  - 获取历史数据');
  console.log('    GET    /api/sensor/stats    - 获取统计信息');
  console.log('    DELETE /api/sensor/history  - 清除历史数据');
  console.log('  使用记录:');
  console.log('    POST   /api/records/upload  - 上传使用记录');
  console.log('    GET    /api/records/list    - 获取记录列表');
  console.log('    GET    /api/records/stats   - 获取使用统计');
  console.log('    GET    /api/records/export  - 导出记录');
  console.log('  用户管理:');
  console.log('    GET    /api/users/list      - 获取用户列表');
  console.log('    POST   /api/users/add       - 添加用户');
  console.log('    PUT    /api/users/update/:id - 更新用户');
  console.log('    DELETE /api/users/delete/:id - 删除用户');
  console.log('  系统设置:');
  console.log('    GET    /api/settings/get    - 获取设置');
  console.log('    PUT    /api/settings/update - 更新设置');
  console.log('  系统信息:');
  console.log('    GET    /api/health          - 健康检查');
  console.log('    GET    /api/info            - 系统信息');
  console.log('');
  console.log('数据存储:');
  console.log(`  最新数据: ${LATEST_FILE}`);
  console.log(`  历史数据: ${HISTORY_FILE} (${historyData.length}条)`);
  console.log(`  使用记录: ${RECORDS_FILE} (${recordsData.length}条)`);
  console.log(`  用户数据: ${USERS_FILE} (${usersData.length}个)`);
  console.log(`  系统设置: ${SETTINGS_FILE}`);
  console.log('========================================');
  console.log('按 Ctrl+C 停止服务器');
  console.log('');
});

// 优雅关闭
process.on('SIGINT', () => {
  console.log('\n正在保存数据...');
  saveLatestData(latestData);
  saveHistoryData(historyData);
  saveRecordsData(recordsData);
  saveUsersData(usersData);
  saveSettingsData(settingsData);
  console.log('数据已保存，服务器已关闭');
  process.exit(0);
});
