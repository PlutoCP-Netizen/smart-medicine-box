/**
 * =========================================================================
 *  ESP32 完整系统 - 智能药箱管理系统
 * =========================================================================
 *  功能：
 *  1. TFT彩色显示屏（ST7735/ILI9341）
 *  2. 4x4矩阵键盘输入
 *  3. WiFi连接 + HTTP API（供微信小程序调用）
 *  4. STM32串口通信（指纹/NFC/传感器）
 *  5. 用户认证与管理
 * -------------------------------------------------------------------------
 *  作者：幽浮喵
 *  日期：2026-03-23
 *  平台：ESP32-S3 (Arduino Framework)
 * =========================================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <TFT_eSPI.h>      // TFT显示库

/* ========================================
 * 配置参数
 * ======================================== */

/* WiFi配置 */
const char* ssid = "YourWiFiSSID";           // 修改为你的WiFi名称
const char* password = "YourWiFiPassword";    // 修改为你的WiFi密码

/* STM32串口配置 */
#define STM32_SERIAL        Serial2
#define STM32_BAUD_RATE     115200
#define STM32_RX_PIN        16
#define STM32_TX_PIN        17

/* 4x4矩阵键盘引脚配置 */
const int ROW_PINS[4] = {13, 12, 14, 27};    // 行引脚（输出）
const int COL_PINS[4] = {26, 25, 33, 32};    // 列引脚（输入上拉）

/* 键盘映射 */
const char KEY_MAP[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

/* 页面定义 */
enum PageType {
    PAGE_MAIN = 0,      // 主页
    PAGE_ENV,           // 环境数据
    PAGE_HEALTH,        // 健康数据
    PAGE_AUTH,          // 认证页面
    PAGE_RECORDS,       // 使用记录
    PAGE_SETTINGS,      // 设置页面
    PAGE_ABOUT,         // 关于页面
    PAGE_COUNT
};

/* ========================================
 * 全局对象
 * ======================================== */

TFT_eSPI tft = TFT_eSPI();          // TFT显示对象
WebServer server(80);                // HTTP服务器

/* ========================================
 * 用户数据库
 * ======================================== */

struct User {
    int fingerprintId;
    String nfcId;
    String userId;
    String userName;
    bool isAdmin;
};

User userDatabase[] = {
    {1, "04:5A:B2:C3", "user_001", "张三", false},
    {2, "04:6B:C3:D4", "user_002", "李四", false},
    {3, "04:7C:D4:E5", "admin_001", "管理员", true},
};
const int USER_COUNT = sizeof(userDatabase) / sizeof(User);

/* ========================================
 * 系统状态
 * ======================================== */

// 当前页面
PageType currentPage = PAGE_MAIN;

// 环境数据
float temperature = 0.0;
float humidity = 0.0;
int gasLevel = 0;

// 健康数据
int heartRate = 0;
int spo2 = 0;

// 系统状态
bool wifiConnected = false;
bool stm32Connected = false;
String lastAuthUser = "";
String lastAuthTime = "";
int totalAccessCount = 0;

// 键盘状态
char lastKey = '\0';
unsigned long lastKeyTime = 0;
const unsigned long DEBOUNCE_DELAY = 200;

// 串口缓冲
String serialBuffer = "";

// 屏幕刷新
unsigned long lastScreenUpdate = 0;
const unsigned long SCREEN_UPDATE_INTERVAL = 1000;

/* ========================================
 * 颜色定义
 * ======================================== */

#define COLOR_BG        TFT_BLACK
#define COLOR_TEXT      TFT_WHITE
#define COLOR_TITLE     TFT_CYAN
#define COLOR_VALUE     TFT_GREEN
#define COLOR_WARNING   TFT_YELLOW
#define COLOR_ERROR     TFT_RED
#define COLOR_ACCENT    TFT_MAGENTA

/* ========================================
 * 函数声明
 * ======================================== */

void setup();
void loop();

// 初始化函数
void initTFT();
void initKeypad();
void initWiFi();
void initWebServer();
void initSTM32();

// 显示函数
void drawPage(PageType page);
void drawMainPage();
void drawEnvPage();
void drawHealthPage();
void drawAuthPage();
void drawRecordsPage();
void drawSettingsPage();
void drawAboutPage();
void drawHeader(const char* title);
void drawStatusBar();
void showMessage(const char* msg, uint16_t color);

// 键盘函数
char scanKeypad();
void handleKeyPress(char key);

// 通信函数
void processSTM32Data();
void parseSTM32Data(String data);
void sendToSTM32(const char* cmd);

// HTTP API处理
void setupAPIRoutes();
void handleAPIStatus();
void handleAPIEnv();
void handleAPIHealth();
void handleAPIAuth();
void handleAPIUsers();
void handleAPIControl();
void handleAPIRecords();
void handleNotFound();
void sendJSONResponse(int code, JsonDocument& doc);
void sendJSONError(int code, const char* message);

// 用户管理
User* findUserByFingerprint(int id);
User* findUserByNFC(String nfcId);
void recordAccess(String userId, String userName, String authType);

/* ========================================
 * 主程序
 * ======================================== */

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println("\n========================================");
    Serial.println("  智能药箱管理系统 - ESP32完整版");
    Serial.println("  TFT + 键盘 + WiFi + 微信小程序");
    Serial.println("========================================");
    Serial.println("  作者：幽浮喵");
    Serial.println("  日期：2026-03-23");
    Serial.println("========================================\n");

    // 初始化各模块
    initTFT();
    initKeypad();
    initSTM32();
    initWiFi();
    initWebServer();

    // 显示主页
    drawPage(PAGE_MAIN);

    Serial.println("\n[系统] 初始化完成！");
}

void loop() {
    // 处理HTTP请求
    server.handleClient();

    // 处理STM32数据
    processSTM32Data();

    // 扫描键盘
    char key = scanKeypad();
    if (key != '\0') {
        handleKeyPress(key);
    }

    // 定时刷新屏幕
    if (millis() - lastScreenUpdate >= SCREEN_UPDATE_INTERVAL) {
        lastScreenUpdate = millis();
        drawStatusBar();
    }

    delay(10);
}

/* ========================================
 * 初始化函数
 * ======================================== */

void initTFT() {
    Serial.println("[TFT] 初始化显示屏...");

    tft.init();
    tft.setRotation(1);  // 横屏
    tft.fillScreen(COLOR_BG);
    tft.setTextColor(COLOR_TEXT, COLOR_BG);
    tft.setTextSize(1);

    // 显示启动画面
    tft.setTextColor(COLOR_TITLE);
    tft.setTextSize(2);
    tft.drawString("Smart MedBox", 40, 50);
    tft.setTextSize(1);
    tft.setTextColor(COLOR_TEXT);
    tft.drawString("Initializing...", 60, 80);

    Serial.println("[TFT] ✓ 显示屏初始化完成");
}

void initKeypad() {
    Serial.println("[键盘] 初始化4x4矩阵键盘...");

    // 设置行引脚为输出
    for (int i = 0; i < 4; i++) {
        pinMode(ROW_PINS[i], OUTPUT);
        digitalWrite(ROW_PINS[i], HIGH);
    }

    // 设置列引脚为输入上拉
    for (int i = 0; i < 4; i++) {
        pinMode(COL_PINS[i], INPUT_PULLUP);
    }

    Serial.println("[键盘] ✓ 键盘初始化完成");
}

void initSTM32() {
    Serial.println("[STM32] 初始化串口通信...");

    STM32_SERIAL.begin(STM32_BAUD_RATE, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);

    delay(500);
    sendToSTM32("PING");

    Serial.println("[STM32] ✓ 串口初始化完成");
}

void initWiFi() {
    Serial.print("[WiFi] 正在连接: ");
    Serial.println(ssid);

    tft.fillScreen(COLOR_BG);
    tft.setTextColor(COLOR_TEXT);
    tft.drawString("Connecting WiFi...", 40, 60);

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        Serial.print(".");
        tft.drawString(".", 40 + attempts * 6, 80);
        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        wifiConnected = true;
        Serial.println("\n[WiFi] ✓ 连接成功!");
        Serial.print("[WiFi] IP: ");
        Serial.println(WiFi.localIP());

        tft.fillScreen(COLOR_BG);
        tft.setTextColor(COLOR_VALUE);
        tft.drawString("WiFi Connected!", 40, 50);
        tft.setTextColor(COLOR_TEXT);
        tft.drawString(WiFi.localIP().toString().c_str(), 50, 70);
        delay(1500);
    } else {
        wifiConnected = false;
        Serial.println("\n[WiFi] ✗ 连接失败!");

        tft.fillScreen(COLOR_BG);
        tft.setTextColor(COLOR_ERROR);
        tft.drawString("WiFi Failed!", 50, 60);
        delay(1500);
    }
}

void initWebServer() {
    Serial.println("[HTTP] 初始化Web服务器...");

    setupAPIRoutes();
    server.begin();

    Serial.println("[HTTP] ✓ Web服务器启动");
}

/* ========================================
 * 显示函数
 * ======================================== */

void drawPage(PageType page) {
    currentPage = page;
    tft.fillScreen(COLOR_BG);

    switch (page) {
        case PAGE_MAIN:     drawMainPage();     break;
        case PAGE_ENV:      drawEnvPage();      break;
        case PAGE_HEALTH:   drawHealthPage();   break;
        case PAGE_AUTH:     drawAuthPage();     break;
        case PAGE_RECORDS:  drawRecordsPage();  break;
        case PAGE_SETTINGS: drawSettingsPage(); break;
        case PAGE_ABOUT:    drawAboutPage();    break;
        default:            drawMainPage();     break;
    }

    drawStatusBar();
}

void drawMainPage() {
    drawHeader("Smart MedBox");

    tft.setTextSize(1);
    tft.setTextColor(COLOR_TEXT);

    // 快捷菜单
    int y = 35;
    tft.drawString("1.Main  2.Env   3.Health", 10, y);
    y += 15;
    tft.drawString("4.Auth  5.Records 6.Set", 10, y);
    y += 20;

    // 环境数据摘要
    tft.setTextColor(COLOR_TITLE);
    tft.drawString("Environment:", 10, y);
    y += 12;
    tft.setTextColor(COLOR_VALUE);
    char buf[32];
    snprintf(buf, sizeof(buf), "T:%.1fC H:%.0f%% G:%d", temperature, humidity, gasLevel);
    tft.drawString(buf, 10, y);
    y += 15;

    // 最近认证
    tft.setTextColor(COLOR_TITLE);
    tft.drawString("Last Auth:", 10, y);
    y += 12;
    tft.setTextColor(COLOR_TEXT);
    if (lastAuthUser.length() > 0) {
        tft.drawString(lastAuthUser.c_str(), 10, y);
    } else {
        tft.drawString("No recent access", 10, y);
    }
}

void drawEnvPage() {
    drawHeader("Environment");

    int y = 40;
    char buf[32];

    // 温度
    tft.setTextColor(COLOR_TITLE);
    tft.drawString("Temperature:", 10, y);
    tft.setTextColor(temperature > 30 ? COLOR_WARNING : COLOR_VALUE);
    snprintf(buf, sizeof(buf), "%.1f C", temperature);
    tft.drawString(buf, 100, y);
    y += 20;

    // 湿度
    tft.setTextColor(COLOR_TITLE);
    tft.drawString("Humidity:", 10, y);
    tft.setTextColor(humidity > 80 ? COLOR_WARNING : COLOR_VALUE);
    snprintf(buf, sizeof(buf), "%.0f %%", humidity);
    tft.drawString(buf, 100, y);
    y += 20;

    // 气体
    tft.setTextColor(COLOR_TITLE);
    tft.drawString("Gas Level:", 10, y);
    tft.setTextColor(gasLevel > 500 ? COLOR_ERROR : COLOR_VALUE);
    snprintf(buf, sizeof(buf), "%d ppm", gasLevel);
    tft.drawString(buf, 100, y);
    y += 25;

    // 提示
    tft.setTextColor(COLOR_TEXT);
    tft.drawString("Press * to refresh", 10, y);
}

void drawHealthPage() {
    drawHeader("Health Data");

    int y = 40;
    char buf[32];

    // 心率
    tft.setTextColor(COLOR_TITLE);
    tft.drawString("Heart Rate:", 10, y);
    if (heartRate > 0) {
        tft.setTextColor(heartRate > 100 ? COLOR_WARNING : COLOR_VALUE);
        snprintf(buf, sizeof(buf), "%d BPM", heartRate);
    } else {
        tft.setTextColor(COLOR_TEXT);
        snprintf(buf, sizeof(buf), "-- BPM");
    }
    tft.drawString(buf, 100, y);
    y += 20;

    // 血氧
    tft.setTextColor(COLOR_TITLE);
    tft.drawString("SpO2:", 10, y);
    if (spo2 > 0) {
        tft.setTextColor(spo2 < 95 ? COLOR_WARNING : COLOR_VALUE);
        snprintf(buf, sizeof(buf), "%d %%", spo2);
    } else {
        tft.setTextColor(COLOR_TEXT);
        snprintf(buf, sizeof(buf), "-- %%");
    }
    tft.drawString(buf, 100, y);
    y += 25;

    // 提示
    tft.setTextColor(COLOR_TEXT);
    tft.drawString("Place finger on sensor", 10, y);
    tft.drawString("Press # to measure", 10, y + 12);
}

void drawAuthPage() {
    drawHeader("Authentication");

    int y = 40;

    tft.setTextColor(COLOR_TEXT);
    tft.drawString("A - Fingerprint Verify", 10, y);
    y += 15;
    tft.drawString("B - NFC Card Verify", 10, y);
    y += 15;
    tft.drawString("C - Register New User", 10, y);
    y += 15;
    tft.drawString("D - Delete User", 10, y);
    y += 20;

    tft.setTextColor(COLOR_TITLE);
    tft.drawString("Total Users:", 10, y);
    tft.setTextColor(COLOR_VALUE);
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", USER_COUNT);
    tft.drawString(buf, 100, y);
}

void drawRecordsPage() {
    drawHeader("Access Records");

    int y = 40;
    char buf[32];

    tft.setTextColor(COLOR_TITLE);
    tft.drawString("Total Access:", 10, y);
    tft.setTextColor(COLOR_VALUE);
    snprintf(buf, sizeof(buf), "%d", totalAccessCount);
    tft.drawString(buf, 110, y);
    y += 20;

    tft.setTextColor(COLOR_TITLE);
    tft.drawString("Last User:", 10, y);
    y += 12;
    tft.setTextColor(COLOR_TEXT);
    if (lastAuthUser.length() > 0) {
        tft.drawString(lastAuthUser.c_str(), 10, y);
        y += 12;
        tft.drawString(lastAuthTime.c_str(), 10, y);
    } else {
        tft.drawString("No records", 10, y);
    }
}

void drawSettingsPage() {
    drawHeader("Settings");

    int y = 40;

    tft.setTextColor(COLOR_TEXT);
    tft.drawString("7 - WiFi Settings", 10, y);
    y += 15;
    tft.drawString("8 - Display Settings", 10, y);
    y += 15;
    tft.drawString("9 - System Reset", 10, y);
    y += 20;

    tft.setTextColor(COLOR_TITLE);
    tft.drawString("WiFi:", 10, y);
    tft.setTextColor(wifiConnected ? COLOR_VALUE : COLOR_ERROR);
    tft.drawString(wifiConnected ? "Connected" : "Disconnected", 60, y);

    if (wifiConnected) {
        y += 12;
        tft.setTextColor(COLOR_TEXT);
        tft.drawString(WiFi.localIP().toString().c_str(), 10, y);
    }
}

void drawAboutPage() {
    drawHeader("About");

    int y = 40;

    tft.setTextColor(COLOR_TITLE);
    tft.drawString("Smart Medicine Box", 10, y);
    y += 15;

    tft.setTextColor(COLOR_TEXT);
    tft.drawString("Version: 1.0.0", 10, y);
    y += 12;
    tft.drawString("Author: YuFoMiao", 10, y);
    y += 12;
    tft.drawString("Date: 2026-03-23", 10, y);
    y += 20;

    tft.setTextColor(COLOR_ACCENT);
    tft.drawString("ESP32 + STM32 + WeChat", 10, y);
}

void drawHeader(const char* title) {
    tft.setTextSize(1);
    tft.setTextColor(COLOR_TITLE);
    tft.drawString(title, 10, 5);

    // 分隔线
    tft.drawLine(0, 20, tft.width(), 20, COLOR_TITLE);
}

void drawStatusBar() {
    int y = tft.height() - 12;

    // 清除状态栏区域
    tft.fillRect(0, y - 2, tft.width(), 14, COLOR_BG);

    // 分隔线
    tft.drawLine(0, y - 2, tft.width(), y - 2, TFT_DARKGREY);

    // WiFi状态
    tft.setTextColor(wifiConnected ? COLOR_VALUE : COLOR_ERROR);
    tft.drawString(wifiConnected ? "WiFi:OK" : "WiFi:--", 5, y);

    // STM32状态
    tft.setTextColor(stm32Connected ? COLOR_VALUE : COLOR_WARNING);
    tft.drawString(stm32Connected ? "STM:OK" : "STM:--", 60, y);

    // 页面指示
    char buf[16];
    snprintf(buf, sizeof(buf), "P:%d/%d", currentPage + 1, PAGE_COUNT);
    tft.setTextColor(COLOR_TEXT);
    tft.drawString(buf, 115, y);
}

void showMessage(const char* msg, uint16_t color) {
    int y = tft.height() / 2;
    tft.fillRect(0, y - 10, tft.width(), 20, COLOR_BG);
    tft.setTextColor(color);
    tft.drawString(msg, 10, y);
    delay(1500);
    drawPage(currentPage);  // 重绘当前页面
}

/* ========================================
 * 键盘函数
 * ======================================== */

char scanKeypad() {
    for (int row = 0; row < 4; row++) {
        digitalWrite(ROW_PINS[row], LOW);

        for (int col = 0; col < 4; col++) {
            if (digitalRead(COL_PINS[col]) == LOW) {
                digitalWrite(ROW_PINS[row], HIGH);

                // 消抖
                if (millis() - lastKeyTime < DEBOUNCE_DELAY) {
                    return '\0';
                }

                lastKeyTime = millis();
                return KEY_MAP[row][col];
            }
        }

        digitalWrite(ROW_PINS[row], HIGH);
    }

    return '\0';
}

void handleKeyPress(char key) {
    Serial.printf("[键盘] 按键: %c\n", key);

    switch (key) {
        // 页面切换
        case '1': drawPage(PAGE_MAIN);     break;
        case '2': drawPage(PAGE_ENV);      break;
        case '3': drawPage(PAGE_HEALTH);   break;
        case '4': drawPage(PAGE_AUTH);     break;
        case '5': drawPage(PAGE_RECORDS);  break;
        case '6': drawPage(PAGE_SETTINGS); break;
        case '0': drawPage(PAGE_ABOUT);    break;

        // 功能键
        case '*':
            // 刷新数据
            sendToSTM32("GET_TEMP");
            showMessage("Refreshing...", COLOR_TITLE);
            break;

        case '#':
            // 测量心率
            sendToSTM32("GET_HR");
            showMessage("Measuring...", COLOR_TITLE);
            break;

        case 'A':
            // 指纹验证
            if (currentPage == PAGE_AUTH) {
                sendToSTM32("FP_VERIFY");
                showMessage("Place finger...", COLOR_TITLE);
            } else {
                // 上一页
                if (currentPage > 0) {
                    drawPage((PageType)(currentPage - 1));
                }
            }
            break;

        case 'B':
            // NFC验证
            if (currentPage == PAGE_AUTH) {
                sendToSTM32("NFC_READ_ID");
                showMessage("Scan NFC card...", COLOR_TITLE);
            } else {
                // 下一页
                if (currentPage < PAGE_COUNT - 1) {
                    drawPage((PageType)(currentPage + 1));
                }
            }
            break;

        case 'C':
            // 确认/录入指纹
            if (currentPage == PAGE_AUTH) {
                sendToSTM32("FP_ENROLL:0");
                showMessage("Enrolling...", COLOR_TITLE);
            }
            break;

        case 'D':
            // 返回主页/删除
            drawPage(PAGE_MAIN);
            break;
    }
}

/* ========================================
 * STM32通信
 * ======================================== */

void processSTM32Data() {
    while (STM32_SERIAL.available()) {
        char c = STM32_SERIAL.read();

        if (c == '\n') {
            if (serialBuffer.length() > 0) {
                parseSTM32Data(serialBuffer);
                serialBuffer = "";
            }
        } else if (c != '\r') {
            serialBuffer += c;
        }
    }
}

void parseSTM32Data(String data) {
    data.trim();
    if (data.length() == 0) return;

    Serial.println("[STM32] RX: " + data);
    stm32Connected = true;

    // 环境数据: ENV:25.5,60,350 或 TEMP:25.5,60,350
    if (data.startsWith("ENV:") || data.startsWith("TEMP:")) {
        int startIdx = data.indexOf(':') + 1;
        int c1 = data.indexOf(',');
        int c2 = data.indexOf(',', c1 + 1);

        if (c1 > 0 && c2 > 0) {
            temperature = data.substring(startIdx, c1).toFloat();
            humidity = data.substring(c1 + 1, c2).toFloat();
            gasLevel = data.substring(c2 + 1).toInt();

            Serial.printf("[环境] T:%.1f H:%.0f G:%d\n", temperature, humidity, gasLevel);

            if (currentPage == PAGE_ENV || currentPage == PAGE_MAIN) {
                drawPage(currentPage);
            }
        }
    }

    // 心率数据: HR:75,98
    else if (data.startsWith("HR:")) {
        int c1 = data.indexOf(',');
        if (c1 > 0) {
            heartRate = data.substring(3, c1).toInt();
            spo2 = data.substring(c1 + 1).toInt();

            Serial.printf("[健康] HR:%d SpO2:%d\n", heartRate, spo2);

            if (currentPage == PAGE_HEALTH) {
                drawPage(PAGE_HEALTH);
            }
        }
    }

    // 指纹验证成功: FP:OK,1,95
    else if (data.startsWith("FP:OK")) {
        int c1 = data.indexOf(',');
        int c2 = data.indexOf(',', c1 + 1);

        if (c1 > 0 && c2 > 0) {
            int fpId = data.substring(c1 + 1, c2).toInt();
            int score = data.substring(c2 + 1).toInt();

            Serial.printf("[指纹] ✓ ID=%d Score=%d\n", fpId, score);

            User* user = findUserByFingerprint(fpId);
            if (user) {
                recordAccess(user->userId, user->userName, "fingerprint");
                showMessage(("Welcome " + user->userName).c_str(), COLOR_VALUE);

                // 开门
                sendToSTM32("SERVO_OPEN:1");
                delay(3000);
                sendToSTM32("SERVO_CLOSE:1");
            } else {
                showMessage("Unknown user!", COLOR_ERROR);
            }
        }
    }

    // 指纹验证失败
    else if (data.startsWith("FP:FAIL")) {
        Serial.println("[指纹] ✗ 验证失败");
        showMessage("Auth Failed!", COLOR_ERROR);
    }

    // NFC卡号: NFC:ID,04:5A:B2:C3
    else if (data.startsWith("NFC:ID")) {
        int c1 = data.indexOf(',');
        if (c1 > 0) {
            String nfcId = data.substring(c1 + 1);
            nfcId.trim();

            Serial.printf("[NFC] Card: %s\n", nfcId.c_str());

            User* user = findUserByNFC(nfcId);
            if (user) {
                recordAccess(user->userId, user->userName, "nfc");
                showMessage(("Welcome " + user->userName).c_str(), COLOR_VALUE);

                // 开门
                sendToSTM32("SERVO_OPEN:1");
                delay(3000);
                sendToSTM32("SERVO_CLOSE:1");
            } else {
                showMessage("Unknown card!", COLOR_ERROR);
            }
        }
    }

    // PONG响应
    else if (data.startsWith("PONG")) {
        stm32Connected = true;
        Serial.println("[STM32] ✓ 连接正常");
    }
}

void sendToSTM32(const char* cmd) {
    STM32_SERIAL.println(cmd);
    Serial.printf("[STM32] TX: %s\n", cmd);
}

/* ========================================
 * HTTP API
 * ======================================== */

void setupAPIRoutes() {
    // CORS预检
    server.on("/api/status",  HTTP_GET,  handleAPIStatus);
    server.on("/api/env",     HTTP_GET,  handleAPIEnv);
    server.on("/api/health",  HTTP_GET,  handleAPIHealth);
    server.on("/api/auth",    HTTP_POST, handleAPIAuth);
    server.on("/api/users",   HTTP_GET,  handleAPIUsers);
    server.on("/api/control", HTTP_POST, handleAPIControl);
    server.on("/api/records", HTTP_GET,  handleAPIRecords);
    server.onNotFound(handleNotFound);

    // 启用CORS
    server.enableCORS(true);
}

void handleAPIStatus() {
    StaticJsonDocument<256> doc;
    doc["status"] = "online";
    doc["wifi"] = wifiConnected;
    doc["stm32"] = stm32Connected;
    doc["uptime"] = millis() / 1000;
    doc["ip"] = WiFi.localIP().toString();

    sendJSONResponse(200, doc);
}

void handleAPIEnv() {
    StaticJsonDocument<256> doc;
    doc["temperature"] = temperature;
    doc["humidity"] = humidity;
    doc["gas"] = gasLevel;
    doc["timestamp"] = millis();

    sendJSONResponse(200, doc);
}

void handleAPIHealth() {
    StaticJsonDocument<256> doc;
    doc["heartRate"] = heartRate;
    doc["spo2"] = spo2;
    doc["timestamp"] = millis();

    sendJSONResponse(200, doc);
}

void handleAPIAuth() {
    if (!server.hasArg("plain")) {
        sendJSONError(400, "Missing request body");
        return;
    }

    StaticJsonDocument<256> reqDoc;
    DeserializationError error = deserializeJson(reqDoc, server.arg("plain"));

    if (error) {
        sendJSONError(400, "Invalid JSON");
        return;
    }

    String authType = reqDoc["type"] | "fingerprint";

    if (authType == "fingerprint") {
        sendToSTM32("FP_VERIFY");
    } else if (authType == "nfc") {
        sendToSTM32("NFC_READ_ID");
    }

    StaticJsonDocument<128> resDoc;
    resDoc["status"] = "pending";
    resDoc["message"] = "Authentication started";

    sendJSONResponse(200, resDoc);
}

void handleAPIUsers() {
    StaticJsonDocument<512> doc;
    JsonArray users = doc.createNestedArray("users");

    for (int i = 0; i < USER_COUNT; i++) {
        JsonObject user = users.createNestedObject();
        user["id"] = userDatabase[i].userId;
        user["name"] = userDatabase[i].userName;
        user["isAdmin"] = userDatabase[i].isAdmin;
    }

    doc["count"] = USER_COUNT;

    sendJSONResponse(200, doc);
}

void handleAPIControl() {
    if (!server.hasArg("plain")) {
        sendJSONError(400, "Missing request body");
        return;
    }

    StaticJsonDocument<256> reqDoc;
    DeserializationError error = deserializeJson(reqDoc, server.arg("plain"));

    if (error) {
        sendJSONError(400, "Invalid JSON");
        return;
    }

    String action = reqDoc["action"] | "";

    if (action == "open") {
        sendToSTM32("SERVO_OPEN:1");
    } else if (action == "close") {
        sendToSTM32("SERVO_CLOSE:1");
    } else if (action == "refresh") {
        sendToSTM32("GET_TEMP");
    } else if (action == "measure_hr") {
        sendToSTM32("GET_HR");
    } else {
        sendJSONError(400, "Unknown action");
        return;
    }

    StaticJsonDocument<128> resDoc;
    resDoc["status"] = "ok";
    resDoc["action"] = action;

    sendJSONResponse(200, resDoc);
}

void handleAPIRecords() {
    StaticJsonDocument<256> doc;
    doc["totalAccess"] = totalAccessCount;
    doc["lastUser"] = lastAuthUser;
    doc["lastTime"] = lastAuthTime;

    sendJSONResponse(200, doc);
}

void handleNotFound() {
    sendJSONError(404, "Not Found");
}

void sendJSONResponse(int code, JsonDocument& doc) {
    String response;
    serializeJson(doc, response);

    server.send(code, "application/json", response);
}

void sendJSONError(int code, const char* message) {
    StaticJsonDocument<128> doc;
    doc["error"] = true;
    doc["message"] = message;

    sendJSONResponse(code, doc);
}

/* ========================================
 * 用户管理
 * ======================================== */

User* findUserByFingerprint(int id) {
    for (int i = 0; i < USER_COUNT; i++) {
        if (userDatabase[i].fingerprintId == id) {
            return &userDatabase[i];
        }
    }
    return nullptr;
}

User* findUserByNFC(String nfcId) {
    for (int i = 0; i < USER_COUNT; i++) {
        if (userDatabase[i].nfcId == nfcId) {
            return &userDatabase[i];
        }
    }
    return nullptr;
}

void recordAccess(String userId, String userName, String authType) {
    totalAccessCount++;
    lastAuthUser = userName;

    // 简单时间戳（实际应使用NTP）
    unsigned long secs = millis() / 1000;
    char buf[32];
    snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu", (secs / 3600) % 24, (secs / 60) % 60, secs % 60);
    lastAuthTime = String(buf);

    Serial.printf("[记录] %s (%s) via %s\n", userName.c_str(), userId.c_str(), authType.c_str());
}
