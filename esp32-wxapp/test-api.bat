@echo off
REM 测试后端API接口的批处理脚本
REM 使用方法：双击运行

echo ========================================
echo ESP32环境监测系统 - API测试工具
echo ========================================
echo.

REM 检查服务器是否运行
echo [1/4] 检查服务器健康状态...
curl -s http://localhost:3000/api/health
if %errorlevel% neq 0 (
    echo.
    echo [错误] 服务器未启动！
    echo 请先运行: npm start
    pause
    exit /b 1
)
echo [成功] 服务器运行正常
echo.

REM 上传测试数据
echo [2/4] 上传测试数据...
curl -X POST http://localhost:3000/api/sensor/upload ^
  -H "Content-Type: application/json" ^
  -d "{\"temperature\":25.5,\"humidity\":60,\"gas\":300}"
echo.
echo.

REM 获取最新数据
echo [3/4] 获取最新数据...
curl -s http://localhost:3000/api/sensor/latest
echo.
echo.

REM 获取历史数据
echo [4/4] 获取历史数据（温度）...
curl -s "http://localhost:3000/api/sensor/history?type=temperature&limit=5"
echo.
echo.

echo ========================================
echo 测试完成！
echo ========================================
echo.
echo 如果看到上面的数据，说明API工作正常
echo 现在可以在小程序中测试了
echo.
pause
