/**
 * =========================================================================
 *  ESP32端简化版 - 智能药箱用户认证
 * =========================================================================
 *  与STM32通信，推送访问记录到手机APP
 * -------------------------------------------------------------------------
 *  作者：幽浮喵
 *  日期：2026-01-27
 *  平台：ESP32-S3 (Arduino Framework)
 * =========================================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

/* ========================================
 * 配置参数
 * ======================================== */

/* WiFi配置 */
const char* ssid = "YourWiFiSSID";          // WiFi名称
const char* password = "YourPassword";       // WiFi密码

/* STM32串口配置 */
#define STM32_SERIAL        Serial1
#define STM32_BAUD_RATE     115200
#define STM32_RX_PIN        18
#define STM32_TX_PIN        17

/* Web服务器配置 */
WebServer server(80);

/* 访问记录结构 */
struct AccessRecord {
    uint8_t fingerprintId;
    char userName[16];
    uint16_t matchScore;
    unsigned long timestamp;
    bool success;
};

/* 访问记录数组（最多保存50条） */
#define MAX_RECORDS 50
AccessRecord accessRecords[MAX_RECORDS];
int recordCount = 0;
int recordIndex = 0;

/* WebSocket客户端列表（用于实时推送） */
#define MAX_CLIENTS 5
WiFiClient clients[MAX_CLIENTS];

/* ========================================
 * 函数声明
 * ======================================== */

void setup();
void loop();
void setupWiFi();
void setupWebServer();
void handleRoot();
void handleGetRecords();
void handleGetLatest();
void handleClearRecords();
void handleNotFound();
void processSTM32Data();
void addAccessRecord(const AccessRecord& record);
void sendToClients(const String& message);
String recordToJson(const AccessRecord& record);

/* ========================================
 * 主程序
 * ======================================== */

void setup() {
    // 初始化串口（调试用）
    Serial.begin(115200);
    delay(1000);

    Serial.println("\n\n========================================");
    Serial.println("  Smart Medicine Box - ESP32 Gateway");
    Serial.println("========================================");
    Serial.println("  Author: 幽浮喵");
    Serial.println("  Date  : 2026-01-27");
    Serial.println("========================================\n");

    // 初始化与STM32通信的串口
    STM32_SERIAL.begin(STM32_BAUD_RATE, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);
    Serial.println("[ESP32] STM32 Serial initialized");

    // 连接WiFi
    setupWiFi();

    // 启动Web服务器
    setupWebServer();

    Serial.println("\n[ESP32] System ready!");
    Serial.println("========================================\n");
}

void loop() {
    // 处理Web服务器请求
    server.handleClient();

    // 处理STM32数据
    processSTM32Data();

    delay(10);
}

/* ========================================
 * WiFi设置
 * ======================================== */

void setupWiFi() {
    Serial.print("[WiFi] Connecting to ");
    Serial.println(ssid);

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 30) {
        delay(500);
        Serial.print(".");
        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\n[WiFi] Connected!");
        Serial.print("[WiFi] IP Address: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("\n[WiFi] Connection failed!");
        Serial.println("[WiFi] Starting AP mode...");
        WiFi.softAP("SmartMedicineBox", "12345678");
        Serial.print("[WiFi] AP IP: ");
        Serial.println(WiFi.softAPIP());
    }
}

/* ========================================
 * Web服务器设置
 * ======================================== */

void setupWebServer() {
    // 路由配置
    server.on("/", handleRoot);
    server.on("/api/records", handleGetRecords);
    server.on("/api/latest", handleGetLatest);
    server.on("/api/clear", handleClearRecords);
    server.onNotFound(handleNotFound);

    // 启动服务器
    server.begin();
    Serial.println("[Web] Server started on port 80");
}

/* ========================================
 * Web服务器处理函数
 * ======================================== */

/**
 * @brief 主页
 */
void handleRoot() {
    String html = "<!DOCTYPE html><html><head>";
    html += "<meta charset='UTF-8'>";
    html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
    html += "<title>智能药箱 - 访问记录</title>";
    html += "<style>";
    html += "body { font-family: Arial, sans-serif; margin: 20px; background: #f5f5f5; }";
    html += ".container { max-width: 800px; margin: 0 auto; background: white; padding: 20px; border-radius: 10px; box-shadow: 0 2px 10px rgba(0,0,0,0.1); }";
    html += "h1 { color: #333; text-align: center; }";
    html += ".record { border: 1px solid #ddd; padding: 15px; margin: 10px 0; border-radius: 5px; }";
    html += ".success { background: #d4edda; border-color: #c3e6cb; }";
    html += ".fail { background: #f8d7da; border-color: #f5c6cb; }";
    html += ".info { display: flex; justify-content: space-between; margin: 5px 0; }";
    html += ".label { font-weight: bold; color: #555; }";
    html += ".value { color: #333; }";
    html += ".btn { background: #007bff; color: white; border: none; padding: 10px 20px; border-radius: 5px; cursor: pointer; margin: 5px; }";
    html += ".btn:hover { background: #0056b3; }";
    html += "</style>";
    html += "</head><body>";
    html += "<div class='container'>";
    html += "<h1>🏥 智能药箱访问记录</h1>";
    html += "<div style='text-align: center; margin: 20px 0;'>";
    html += "<button class='btn' onclick='refresh()'>刷新</button>";
    html += "<button class='btn' onclick='clearRecords()'>清空记录</button>";
    html += "</div>";
    html += "<div id='records'></div>";
    html += "</div>";
    html += "<script>";
    html += "function refresh() { location.reload(); }";
    html += "function clearRecords() { if(confirm('确定清空所有记录？')) { fetch('/api/clear').then(() => location.reload()); } }";
    html += "function loadRecords() {";
    html += "  fetch('/api/records').then(r => r.json()).then(data => {";
    html += "    let html = '';";
    html += "    data.records.forEach(r => {";
    html += "      html += '<div class=\"record ' + (r.success ? 'success' : 'fail') + '\">';";
    html += "      html += '<div class=\"info\"><span class=\"label\">用户姓名：</span><span class=\"value\">' + r.userName + '</span></div>';";
    html += "      html += '<div class=\"info\"><span class=\"label\">指纹ID：</span><span class=\"value\">' + r.fingerprintId + '</span></div>';";
    html += "      html += '<div class=\"info\"><span class=\"label\">匹配得分：</span><span class=\"value\">' + r.matchScore + '</span></div>';";
    html += "      html += '<div class=\"info\"><span class=\"label\">访问时间：</span><span class=\"value\">' + new Date(r.timestamp * 1000).toLocaleString('zh-CN') + '</span></div>';";
    html += "      html += '<div class=\"info\"><span class=\"label\">状态：</span><span class=\"value\">' + (r.success ? '✓ 验证成功' : '✗ 验证失败') + '</span></div>';";
    html += "      html += '</div>';";
    html += "    });";
    html += "    document.getElementById('records').innerHTML = html || '<p style=\"text-align:center;color:#999;\">暂无访问记录</p>';";
    html += "  });";
    html += "}";
    html += "loadRecords();";
    html += "setInterval(loadRecords, 5000);";  // 每5秒自动刷新
    html += "</script>";
    html += "</body></html>";

    server.send(200, "text/html", html);
}

/**
 * @brief 获取所有访问记录（JSON格式）
 */
void handleGetRecords() {
    StaticJsonDocument<4096> doc;
    JsonArray records = doc.createNestedArray("records");

    for (int i = 0; i < recordCount; i++) {
        JsonObject record = records.createNestedObject();
        record["fingerprintId"] = accessRecords[i].fingerprintId;
        record["userName"] = accessRecords[i].userName;
        record["matchScore"] = accessRecords[i].matchScore;
        record["timestamp"] = accessRecords[i].timestamp;
        record["success"] = accessRecords[i].success;
    }

    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
}

/**
 * @brief 获取最新访问记录
 */
void handleGetLatest() {
    if (recordCount == 0) {
        server.send(200, "application/json", "{\"error\":\"No records\"}");
        return;
    }

    int latestIndex = (recordIndex - 1 + MAX_RECORDS) % MAX_RECORDS;
    if (latestIndex < 0 || latestIndex >= recordCount) {
        latestIndex = recordCount - 1;
    }

    String json = recordToJson(accessRecords[latestIndex]);
    server.send(200, "application/json", json);
}

/**
 * @brief 清空访问记录
 */
void handleClearRecords() {
    recordCount = 0;
    recordIndex = 0;
    server.send(200, "application/json", "{\"success\":true}");
    Serial.println("[Web] Records cleared");
}

/**
 * @brief 404处理
 */
void handleNotFound() {
    server.send(404, "text/plain", "404: Not Found");
}

/* ========================================
 * STM32数据处理
 * ======================================== */

/**
 * @brief 处理STM32发送的数据
 */
void processSTM32Data() {
    static String buffer = "";

    while (STM32_SERIAL.available()) {
        char c = STM32_SERIAL.read();

        if (c == '\n' || c == '\r') {
            if (buffer.length() > 0) {
                Serial.println("[STM32] RX: " + buffer);

                // 解析验证成功的消息
                if (buffer.startsWith("VERIFY_OK:")) {
                    // 格式: VERIFY_OK:id,score,name
                    int firstComma = buffer.indexOf(',');
                    int secondComma = buffer.indexOf(',', firstComma + 1);

                    if (firstComma > 0 && secondComma > 0) {
                        AccessRecord record;
                        record.fingerprintId = buffer.substring(10, firstComma).toInt();
                        record.matchScore = buffer.substring(firstComma + 1, secondComma).toInt();
                        String name = buffer.substring(secondComma + 1);
                        strncpy(record.userName, name.c_str(), sizeof(record.userName) - 1);
                        record.userName[sizeof(record.userName) - 1] = '\0';
                        record.timestamp = millis() / 1000;
                        record.success = true;

                        addAccessRecord(record);

                        Serial.println("[Access] ✓ User verified: " + String(record.userName));
                    }
                }
                // 解析验证失败的消息
                else if (buffer.startsWith("VERIFY_FAIL")) {
                    AccessRecord record;
                    record.fingerprintId = 0;
                    strcpy(record.userName, "Unknown");
                    record.matchScore = 0;
                    record.timestamp = millis() / 1000;
                    record.success = false;

                    addAccessRecord(record);

                    Serial.println("[Access] ✗ Verification failed");
                }

                buffer = "";
            }
        } else {
            buffer += c;
        }
    }
}

/**
 * @brief 添加访问记录
 */
void addAccessRecord(const AccessRecord& record) {
    accessRecords[recordIndex] = record;
    recordIndex = (recordIndex + 1) % MAX_RECORDS;

    if (recordCount < MAX_RECORDS) {
        recordCount++;
    }

    // 推送到所有连接的客户端
    String json = recordToJson(record);
    sendToClients(json);

    Serial.println("[Record] Added: " + String(record.userName));
}

/**
 * @brief 发送消息到所有客户端
 */
void sendToClients(const String& message) {
    // 这里可以实现WebSocket推送
    // 或者使用Server-Sent Events (SSE)
    // 简化版本中，客户端通过轮询获取最新数据
}

/**
 * @brief 将访问记录转换为JSON字符串
 */
String recordToJson(const AccessRecord& record) {
    StaticJsonDocument<256> doc;
    doc["fingerprintId"] = record.fingerprintId;
    doc["userName"] = record.userName;
    doc["matchScore"] = record.matchScore;
    doc["timestamp"] = record.timestamp;
    doc["success"] = record.success;

    String json;
    serializeJson(doc, json);
    return json;
}
