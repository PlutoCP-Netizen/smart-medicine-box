// 配置文件 - 方便统一管理所有配置
module.exports = {
  // 服务器配置
  server: {
    port: 3000,
    host: '0.0.0.0'  // 监听所有网络接口，让ESP32能连接
  },

  // 数据存储配置
  storage: {
    maxHistoryRecords: 100,  // 最多保存100条历史记录
    saveInterval: 5000       // 每5秒保存一次（如果有新数据）
  },

  // CORS配置
  cors: {
    enabled: true,
    origin: '*'  // 生产环境应该改为具体域名
  },

  // 日志配置
  logging: {
    enabled: true,
    level: 'info'  // debug, info, warn, error
  },

  // 数据验证配置
  validation: {
    temperature: {
      min: -40,
      max: 80
    },
    humidity: {
      min: 0,
      max: 100
    },
    gas: {
      min: 0,
      max: 10000
    }
  }
};
