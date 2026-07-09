/**
 * =========================================================================
 *  ESP32完整网关 - 智能药箱管理系统 (增强版)
 * =========================================================================
 *  功能：
 *  1. 接收STM32环境数据（温度、湿度、气体）并上传到服务器
 *  2. 接收STM32心率血氧数据并上传到服务器
 *  3. 接收STM32指纹验证结果并上传使用记录
 *  4. 接收STM32 NFC验证结果并上传使用记录
 *  5. 用户数据库管理
 * -------------------------------------------------------------------------
 *  作者：幽浮喵
 *  日期：2026-01-30
 *  平台：ESP32-S3 (Arduino Framework)
 * =========================================================================
 */

#include <WiFi.h>
#include <HTTPClient.h>

/* ========================================
 * 配置参数
 * ======================================== */

/* WiFi配置 */
const char* ssid = "family";              // 修改为你的WiFi名称
const char* password = "cwh18903329773";       // 修改为你的WiFi密码

/* 服务器配置 */
const char* serverUrl = "http://192.168.0.105:3000/api";  // 主人的服务器地址

/* STM32串口配置 */
#define STM32_SERIAL        Serial2
#define STM32_BAUD_RATE     115200
#define STM32_RX_PIN        16
#define STM32_TX_PIN        17

/* 上传间隔（毫秒） */
#define UPLOAD_INTERVAL     5000    // 环境数据每5秒上传一次

/* ========================================
 * 用户数据库
 * ======================================== */

struct User {
    int fingerprintId;      // 指纹ID
    String nfcId;           // NFC卡号
    String userId;          // 用户ID
    String userName;        // 用户姓名
};

// 用户数据库（根据实际情况修改）
User userDatabase[] = {
    {1, "04:5A:B2:C3", "user_001", "张三"},
    {2, "04:6B:C3:D4", "user_002", "李四"},
    {3, "04:7C:D4:E5", "user_003", "王五"},
};

const int userCount = sizeof(userDatabase) / sizeof(User);

/* ========================================
 * 全局变量
 * ======================================== */

unsigned long lastUploadTime = 0;
String serialBuffer = "";

// 最新环境数据
float currentTemperature = 0.0;
float currentHumidity = 0.0;
int currentGas = 0;

// 最新心率血氧数据
int currentHeartRate = 0;
int currentSpO2 = 0;

/* ========================================
 * 函数声明
 * ======================================== */

void setup();
void loop();
void setupWiFi();
void processSTM32Data();
void uploadSensorData(float temp, float humi, int gas);
void uploadHealthData(int hr, int spo2);
void uploadUsageRecord(String userId, String userName, String authType, int fingerprintId = -1, String nfcId = "");
User* findUserByFingerprint(int fingerprintId);
User* findUserByNFC(String nfcId);
void parseSerialData(String data);

/* ========================================
 * 主程序
 * ======================================== */

void setup() {
    // 初始化串口（调试用）
    Serial.begin(115200);
    delay(1000);

    Serial.println("\n\n========================================");
    Serial.println("  智能药箱管理系统 - ESP32网关");
    Serial.println("========================================");
    Serial.println("  作者：幽浮喵");
    Serial.println("  日期：2026-01-30");
    Serial.println("========================================\n");

    // 初始化STM32串口
    STM32_SERIAL.begin(STM32_BAUD_RATE, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);
    Serial.println("[初始化] STM32串口已启动");

    // 连接WiFi
    setupWiFi();

    Serial.println("\n[系统] 初始化完成，开始运行...\n");
}

void loop() {
    // 处理STM32数据
    processSTM32Data();

    // 定时上传环境数据
    if (millis() - lastUploadTime >= UPLOAD_INTERVAL) {
        lastUploadTime = millis();

        if (currentTemperature > 0 || currentHumidity > 0 || currentGas > 0) {
            uploadSensorData(currentTemperature, currentHumidity, currentGas);
        }

        // 如果有心率血氧数据也上传
        if (currentHeartRate > 0) {
            uploadHealthData(currentHeartRate, currentSpO2);
        }
    }

    delay(10);
}

/* ========================================
 * WiFi连接
 * ======================================== */

void setupWiFi() {
    Serial.print("[WiFi] 正在连接到: ");
    Serial.println(ssid);

    WiFi.begin(ssid, password);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        Serial.print(".");
        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\n[WiFi] ✓ 连接成功!");
        Serial.print("[WiFi] IP地址: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("\n[WiFi] ✗ 连接失败!");
        Serial.println("[WiFi] 将在离线模式下运行");
    }
}

/* ========================================
 * STM32数据处理
 * ======================================== */

void processSTM32Data() {
    while (STM32_SERIAL.available()) {
        char c = STM32_SERIAL.read();

        if (c == '\n') {
            if (serialBuffer.length() > 0) {
                parseSerialData(serialBuffer);
                serialBuffer = "";
            }
        } else if (c != '\r') {
            serialBuffer += c;
        }
    }
}

void parseSerialData(String data) {
    data.trim();

    if (data.length() == 0) return;

    Serial.println("[接收] " + data);

    // ========== 环境数据 ==========
    // 格式: ENV:25.5,60,350
    if (data.startsWith("ENV:")) {
        int firstComma = data.indexOf(',');
        int secondComma = data.indexOf(',', firstComma + 1);

        if (firstComma > 0 && secondComma > 0) {
            currentTemperature = data.substring(4, firstComma).toFloat();
            currentHumidity = data.substring(firstComma + 1, secondComma).toFloat();
            currentGas = data.substring(secondComma + 1).toInt();

            Serial.printf("[环境] 温度:%.1f°C, 湿度:%.0f%%, 气体:%d\n",
                currentTemperature, currentHumidity, currentGas);
        }
    }

    // ========== 心率血氧数据 ==========
    // 格式: HR:75,98
    else if (data.startsWith("HR:")) {
        int commaPos = data.indexOf(',');
        if (commaPos > 0) {
            currentHeartRate = data.substring(3, commaPos).toInt();
            currentSpO2 = data.substring(commaPos + 1).toInt();

            Serial.printf("[健康] 心率:%d BPM, 血氧:%d%%\n",
                currentHeartRate, currentSpO2);
        }
    }

    // ========== 指纹验证成功 ==========
    // 格式: FP:OK,1,95
    else if (data.startsWith("FP:OK")) {
        int firstComma = data.indexOf(',');
        int secondComma = data.indexOf(',', firstComma + 1);

        if (firstComma > 0 && secondComma > 0) {
            int fingerprintId = data.substring(firstComma + 1, secondComma).toInt();
            int matchScore = data.substring(secondComma + 1).toInt();

            Serial.printf("[指纹] ✓ 验证成功! ID=%d, 匹配分数=%d\n", fingerprintId, matchScore);

            User* user = findUserByFingerprint(fingerprintId);
            if (user != nullptr) {
                Serial.printf("[用户] %s (ID:%s)\n", user->userName.c_str(), user->userId.c_str());
                uploadUsageRecord(user->userId, user->userName, "fingerprint", fingerprintId);

                Serial.println("[控制] 自动开门...");
                STM32_SERIAL.println("SERVO_OPEN:1");
                delay(3000);
                STM32_SERIAL.println("SERVO_CLOSE:1");
            } else {
                Serial.println("[用户] ✗ 未找到用户信息");
                uploadUsageRecord("unknown", "未知用户", "fingerprint", fingerprintId);
            }
        }
    }

    // ========== 指纹验证失败 ==========
    else if (data.startsWith("FP:FAIL")) {
        Serial.println("[指纹] ✗ 验证失败!");
        uploadUsageRecord("unknown", "验证失败", "fingerprint", -1);
    }

    // ========== NFC卡号读取 ==========
    // 格式: NFC:ID,04:5A:B2:C3
    else if (data.startsWith("NFC:ID")) {
        int commaPos = data.indexOf(',');
        if (commaPos > 0) {
            String nfcId = data.substring(commaPos + 1);
            nfcId.trim();

            Serial.printf("[NFC] 🎴 卡号: %s\n", nfcId.c_str());

            User* user = findUserByNFC(nfcId);
            if (user != nullptr) {
                Serial.printf("[用户] %s (ID:%s)\n", user->userName.c_str(), user->userId.c_str());
                uploadUsageRecord(user->userId, user->userName, "nfc", -1, nfcId);

                Serial.println("[控制] 自动开门...");
                STM32_SERIAL.println("SERVO_OPEN:1");
                delay(3000);
                STM32_SERIAL.println("SERVO_CLOSE:1");
            } else {
                Serial.println("[用户] ✗ 未找到用户信息");
                uploadUsageRecord("unknown", "未知用户", "nfc", -1, nfcId);
            }
        }
    }

    // ========== 其他响应 ==========
    else if (data.startsWith("PONG")) {
        Serial.println("[通信] ✓ STM32响应正常");
    }
}

/* ========================================
 * 数据上传
 * ======================================== */

void uploadSensorData(float temp, float humi, int gas) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[上传] ✗ WiFi未连接");
        return;
    }

    HTTPClient http;
    String url = String(serverUrl) + "/sensor/upload";

    http.begin(url);
    http.addHeader("Content-Type", "application/json");

    String payload = "{";
    payload += "\"temperature\":" + String(temp, 1) + ",";
    payload += "\"humidity\":" + String(humi, 0) + ",";
    payload += "\"gas\":" + String(gas);
    payload += "}";

    Serial.println("[上传] 环境: " + payload);

    int httpCode = http.POST(payload);

    if (httpCode == 200) {
        Serial.println("[上传] ✓ 环境数据成功");
    } else {
        Serial.printf("[上传] ✗ 失败 HTTP:%d\n", httpCode);
    }

    http.end();
}

void uploadHealthData(int hr, int spo2) {
    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

    HTTPClient http;
    String url = String(serverUrl) + "/health/upload";

    http.begin(url);
    http.addHeader("Content-Type", "application/json");

    String payload = "{";
    payload += "\"heartRate\":" + String(hr) + ",";
    payload += "\"spo2\":" + String(spo2);
    payload += "}";

    Serial.println("[上传] 健康: " + payload);

    int httpCode = http.POST(payload);

    if (httpCode == 200) {
        Serial.println("[上传] ✓ 健康数据成功");
    } else {
        Serial.printf("[上传] ✗ 失败 HTTP:%d\n", httpCode);
    }

    http.end();
}

void uploadUsageRecord(String userId, String userName, String authType, int fingerprintId, String nfcId) {
    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

    HTTPClient http;
    String url = String(serverUrl) + "/records/upload";

    http.begin(url);
    http.addHeader("Content-Type", "application/json");

    String payload = "{";
    payload += "\"userId\":\"" + userId + "\",";
    payload += "\"userName\":\"" + userName + "\",";
    payload += "\"authType\":\"" + authType + "\"";

    if (fingerprintId >= 0) {
        payload += ",\"fingerprintId\":" + String(fingerprintId);
    }

    if (nfcId.length() > 0) {
        payload += ",\"nfcId\":\"" + nfcId + "\"";
    }

    payload += "}";

    Serial.println("[上传] 记录: " + payload);

    int httpCode = http.POST(payload);

    if (httpCode == 200) {
        Serial.println("[上传] ✓ 使用记录成功");
    } else {
        Serial.printf("[上传] ✗ 失败 HTTP:%d\n", httpCode);
    }

    http.end();
}

/* ========================================
 * 用户查找
 * ======================================== */

User* findUserByFingerprint(int fingerprintId) {
    for (int i = 0; i < userCount; i++) {
        if (userDatabase[i].fingerprintId == fingerprintId) {
            return &userDatabase[i];
        }
    }
    return nullptr;
}

User* findUserByNFC(String nfcId) {
    for (int i = 0; i < userCount; i++) {
        if (userDatabase[i].nfcId == nfcId) {
            return &userDatabase[i];
        }
    }
    return nullptr;
}
