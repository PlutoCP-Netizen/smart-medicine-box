@echo off
chcp 65001 >nul
echo ========================================
echo   智能药箱传感器监控系统 - 快速启动
echo ========================================
echo.
echo 【当前配置】
echo 服务器地址: http://192.168.0.105:3000
echo WiFi网络: 需要在ESP32代码中配置
echo.
echo ========================================
echo   启动步骤
echo ========================================
echo.
echo 1. 启动Node.js服务器
echo    正在启动...
echo.

cd /d C:\Users\76640\Desktop\esp32-wxapp

start cmd /k "title 服务器 - Node.js && color 0A && node server-example.js"

timeout /t 2 >nul

echo.
echo ✓ 服务器已启动在新窗口
echo.
echo ========================================
echo   后续步骤
echo ========================================
echo.
echo 2. 烧录STM32程序
echo    - 打开 RT-Thread Studio
echo    - 编译并烧录项目
echo    - 打开串口终端（115200）
echo    - 执行: sensor_hub_auto on
echo.
echo 3. 烧录ESP32程序
echo    - 打开 Arduino IDE
echo    - 修改WiFi配置（ssid和password）
echo    - 烧录 ESP32_Gateway_Enhanced.ino
echo    - 查看串口日志
echo.
echo 4. 打开微信小程序
echo    - 打开微信开发者工具
echo    - 导入项目: C:\Users\76640\Desktop\esp32-wxapp
echo    - 勾选"不校验合法域名"
echo    - 编译运行
echo.
echo ========================================
echo   测试API
echo ========================================
echo.
echo 浏览器访问: http://192.168.0.105:3000/api/sensor/latest
echo.
echo 按任意键退出...
pause >nul
