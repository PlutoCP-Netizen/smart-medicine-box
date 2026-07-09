@echo off
REM 快速启动后端服务器
REM 使用方法：双击运行

echo ========================================
echo ESP32环境监测系统 - 服务器启动
echo ========================================
echo.

REM 检查Node.js是否安装
echo [1/3] 检查Node.js环境...
node -v >nul 2>&1
if %errorlevel% neq 0 (
    echo [错误] 未检测到Node.js！
    echo 请先安装Node.js: https://nodejs.org/
    pause
    exit /b 1
)
echo [成功] Node.js已安装
node -v
echo.

REM 检查依赖是否安装
echo [2/3] 检查依赖包...
if not exist "node_modules" (
    echo [提示] 首次运行，正在安装依赖...
    call npm install
    if %errorlevel% neq 0 (
        echo [错误] 依赖安装失败！
        pause
        exit /b 1
    )
    echo [成功] 依赖安装完成
) else (
    echo [成功] 依赖已安装
)
echo.

REM 启动服务器
echo [3/3] 启动服务器...
echo ========================================
echo 服务器地址: http://localhost:3000
echo API文档: 查看 README.md
echo 按 Ctrl+C 停止服务器
echo ========================================
echo.
node server-example.js
