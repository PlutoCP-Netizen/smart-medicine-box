// 小程序入口文件
App({
  globalData: {
    // 服务器配置（开发环境使用局域网IP，可以在手机上测试）
    serverUrl: 'http://10.240.64.31:3000/api',  // 电脑局域网IP
    deviceId: 'ESP32_001',

    // 传感器数据
    sensorData: {
      temperature: 0,
      humidity: 0,
      gas: 0,
      updateTime: ''
    }
  },

  onLaunch() {
    console.log('小程序启动');
  }
})
