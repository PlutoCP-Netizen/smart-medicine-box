# ESP32 完整系统 - 智能药箱管理系统

> 作者：幽浮喵
> 日期：2026-03-23
> 平台：ESP32-S3 (Arduino Framework)

## 功能特性

- ✅ **TFT彩色显示屏** - 支持ST7735/ST7789/ILI9341
- ✅ **4x4矩阵键盘** - 页面切换和功能控制
- ✅ **WiFi连接** - 自动连接并提供HTTP API
- ✅ **微信小程序联动** - RESTful API接口
- ✅ **STM32通信** - 串口数据交互
- ✅ **用户认证** - 指纹/NFC双重验证
- ✅ **环境监测** - 温湿度/气体数据显示
- ✅ **健康监测** - 心率/血氧数据显示

## 硬件连接

### TFT显示屏 (SPI)

| TFT引脚 | ESP32引脚 |
|---------|----------|
| VCC     | 3.3V     |
| GND     | GND      |
| CS      | GPIO5    |
| RST     | GPIO4    |
| DC      | GPIO2    |
| MOSI    | GPIO23   |
| SCK     | GPIO18   |
| BL      | GPIO15   |

### 4x4矩阵键盘

| 键盘引脚 | ESP32引脚 |
|---------|----------|
| ROW1    | GPIO13   |
| ROW2    | GPIO12   |
| ROW3    | GPIO14   |
| ROW4    | GPIO27   |
| COL1    | GPIO26   |
| COL2    | GPIO25   |
| COL3    | GPIO33   |
| COL4    | GPIO32   |

### STM32通信 (UART)

| 功能   | ESP32引脚 | STM32引脚 |
|--------|----------|----------|
| TX     | GPIO17   | RX       |
| RX     | GPIO16   | TX       |
| GND    | GND      | GND      |

## 键盘功能映射

```
+-----+-----+-----+-----+
|  1  |  2  |  3  |  A  |
| 主页 | 环境 | 健康 | ←/指纹|
+-----+-----+-----+-----+
|  4  |  5  |  6  |  B  |
| 认证 | 记录 | 设置 | →/NFC |
+-----+-----+-----+-----+
|  7  |  8  |  9  |  C  |
| WiFi| 显示 | 重置 | 确认  |
+-----+-----+-----+-----+
|  *  |  0  |  #  |  D  |
| 刷新 | 关于 | 测量 | 返回  |
+-----+-----+-----+-----+
```

## 微信小程序 API

### 获取系统状态
```
GET /api/status
Response: {
  "status": "online",
  "wifi": true,
  "stm32": true,
  "uptime": 12345,
  "ip": "192.168.1.100"
}
```

### 获取环境数据
```
GET /api/env
Response: {
  "temperature": 25.5,
  "humidity": 60,
  "gas": 350,
  "timestamp": 123456789
}
```

### 获取健康数据
```
GET /api/health
Response: {
  "heartRate": 75,
  "spo2": 98,
  "timestamp": 123456789
}
```

### 触发认证
```
POST /api/auth
Body: {"type": "fingerprint"} 或 {"type": "nfc"}
Response: {
  "status": "pending",
  "message": "Authentication started"
}
```

### 获取用户列表
```
GET /api/users
Response: {
  "users": [
    {"id": "user_001", "name": "张三", "isAdmin": false},
    ...
  ],
  "count": 3
}
```

### 控制操作
```
POST /api/control
Body: {"action": "open"} // 开门
      {"action": "close"} // 关门
      {"action": "refresh"} // 刷新数据
      {"action": "measure_hr"} // 测量心率
Response: {
  "status": "ok",
  "action": "open"
}
```

### 获取访问记录
```
GET /api/records
Response: {
  "totalAccess": 10,
  "lastUser": "张三",
  "lastTime": "12:30:45"
}
```

## 安装依赖库

在Arduino IDE中安装以下库：

1. **TFT_eSPI** - TFT显示驱动
2. **ArduinoJson** - JSON解析
3. **WiFi** (内置)
4. **WebServer** (内置)

## 配置步骤

1. 将 `User_Setup.h` 复制到 `Arduino/libraries/TFT_eSPI/` 目录
2. 根据实际屏幕修改驱动和引脚配置
3. 修改代码中的WiFi名称和密码
4. 上传代码到ESP32

## 微信小程序示例

```javascript
// 获取环境数据
wx.request({
  url: 'http://ESP32_IP/api/env',
  method: 'GET',
  success: (res) => {
    console.log('温度:', res.data.temperature);
    console.log('湿度:', res.data.humidity);
  }
});

// 控制开门
wx.request({
  url: 'http://ESP32_IP/api/control',
  method: 'POST',
  data: { action: 'open' },
  success: (res) => {
    console.log('开门成功');
  }
});
```

## 注意事项

1. WiFi需要与微信小程序在同一局域网
2. TFT引脚可根据实际硬件修改
3. 键盘引脚避开已被STM32串口占用的GPIO16/17
4. 首次使用需要配置TFT_eSPI的User_Setup.h

## 许可证

MIT License - 自由使用和修改
