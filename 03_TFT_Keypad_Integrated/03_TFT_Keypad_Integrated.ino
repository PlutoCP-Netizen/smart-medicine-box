/*
 * ESP32 Environment Monitor System
 * TFT屏幕 + 4x4矩阵键盘 + 多页面显示系统
 *
 * 硬件连接:
 * TFT屏幕    ESP32引脚
 * -----------------------
 * clk   →   GPIO7
 * sdi   →   GPIO8
 * cs    →   GPIO9
 * rs    →   GPIO10
 * rst   →   GPIO11
 * led   →   3.3V
 *
 * 键盘引脚    ESP32引脚
 * -----------------------
 * ROW1   →   GPIO13
 * ROW2   →   GPIO12
 * ROW3   →   GPIO14
 * ROW4   →   GPIO15
 * COL1   →   GPIO16
 * COL2   →   GPIO4
 * COL3   →   GPIO5
 * COL4   →   GPIO19  (改用GPIO19，GPIO6连接到Flash不可用)
 *
 * 串口引脚（接STM32）
 * ESP32     STM32
 * -----------------
 * RX(GPIO18) → TX
 * TX(GPIO17) → RX
 * GND        → GND
 */

#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <WiFi.h>
#include <HTTPClient.h>

// ========== TFT屏幕配置 ==========
#define TFT_CS     9
#define TFT_RST    11
#define TFT_DC     10
#define TFT_SCLK   7
#define TFT_MOSI   8
Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);

// ========== 矩阵键盘配置 ==========
const int rowPins[4] = {13, 12, 14, 15};
const int colPins[4] = {16, 4, 5, 19};  // COL4用GPIO19
const char keyMap[4][4] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

// ========== 串口配置 ==========
#define RXD2 18
#define TXD2 17

// ========== WiFi配置 ==========
const char* ssid = "cp";                  // WiFi名称
const char* password = "766404129";       // WiFi密码
const char* serverUrl = "http://10.240.64.31:3000/api/sensor/upload";  // 电脑IP
const char* authServerUrl = "http://10.240.64.31:3000/api/records/upload";  // 电脑IP

// 云端上传开关（有服务器时设为 true）
#define ENABLE_CLOUD_UPLOAD true

// ========== 用户数据库 ==========
struct UserInfo {
  String userId;
  String userName;
  int fingerprintId;
  String nfcId;
  String role;
};

UserInfo users[] = {
  {"user_001", "张三", 1, "04:5A:B2:C3", "admin"},
  {"user_002", "李四", 2, "04:6B:C3:D4", "user"},
  {"user_003", "王五", 3, "04:7C:D4:E5", "user"}
};
int userCount = 3;

// ========== 页面定义 ==========
enum Page {
  PAGE_MAIN = 0,      // 主页面
  PAGE_TEMP = 1,      // 温度详情
  PAGE_HUMI = 2,      // 湿度详情
  PAGE_GAS = 3,       // 气体详情
  PAGE_SYSTEM = 4,    // 系统信息
  PAGE_HISTORY = 5,   // 历史数据
  PAGE_SETTINGS = 6,  // 设置
  PAGE_ABOUT = 7,     // 关于
  PAGE_AUTH = 8,      // 认证页面
  PAGE_COUNT = 9      // 总页面数
};

// ========== 全局变量 ==========
Page currentPage = PAGE_MAIN;
Page lastDisplayedPage = PAGE_COUNT;  // 新增：记录上次显示的页面，避免重复刷新
char lastKey = '\0';
unsigned long lastKeyTime = 0;
const unsigned long debounceDelay = 50;

// 模拟认证用户循环索引
int simAuthIndex = 0;  // 0=张三, 1=李四, 2=王五

// 双击检测变量
unsigned long lastClickTime2 = 0;  // 按键2上次按下时间
unsigned long lastClickTime3 = 0;  // 按键3上次按下时间
const unsigned long doubleClickTime = 400;  // 双击判定时间(ms)

// 传感器数据
struct SensorData {
  float temperature;
  float humidity;
  int gasConcentration;
  float tempMax;
  float tempMin;
  float tempAvg;
  float humiMax;
  float humiMin;
  float humiAvg;
  int gasMax;
  bool wifiConnected;
  bool cloudConnected;
  unsigned long uptime;
  int uploadCount;
} sensorData;

// 上次显示的数据（用于判断是否需要更新）
struct LastDisplayData {
  float temperature;
  float humidity;
  int gasConcentration;
} lastDisplayData;

// ========== 函数声明 ==========
void initKeypad();
char scanKeypad();
void handleKeyPress(char key);
void displayPage(Page page);
void displayMainPage();
void updateMainPageData();  // 新增：只更新主页面数据
void displayTempPage();
void updateTempPageData();  // 新增：只更新温度页数据
void displayHumiPage();
void updateHumiPageData();  // 新增：只更新湿度页数据
void displayGasPage();
void updateGasPageData();   // 新增：只更新气体页数据
void displaySystemPage();
void displayHistoryPage();
void displaySettingsPage();
void displayAboutPage();
void displayAuthPage();     // 新增：认证页面
void parseSerialData(String data);
void updateSensorData();
void updateCurrentPageData();  // 新增：根据当前页面更新数据
void uploadToServer();          // 新增：上传数据到服务器
// 认证相关函数
UserInfo* getUserByFingerprintId(int fingerprintId);
UserInfo* getUserByNfcId(String nfcId);
void uploadAuthRecord(String userId, String userName, String authType, int fingerprintId, String nfcId);
void testFingerprintSimulated();
void testNFCSimulated();
void listUsers();

// ========== Setup ==========
void setup() {
  Serial.begin(115200);
  Serial2.begin(115200, SERIAL_8N1, RXD2, TXD2);

  // 等待USB CDC串口就绪（ESP32-S3需要，最多等3秒）
  unsigned long startTime = millis();
  while (!Serial && (millis() - startTime < 3000)) {
    delay(10);
  }

  Serial.println("\n=== ESP32 Environment Monitor ===");

  // 初始化TFT屏幕
  tft.initR(INITR_BLACKTAB);
  tft.fillScreen(ST7735_BLACK);

  // 显示启动画面
  tft.setCursor(20, 50);
  tft.setTextColor(ST7735_CYAN);
  tft.setTextSize(2);
  tft.println("System");
  tft.setCursor(15, 70);
  tft.println("Starting");
  delay(1000);

  // 连接WiFi
  tft.fillScreen(ST7735_BLACK);
  tft.setCursor(10, 50);
  tft.setTextSize(1);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("Connecting WiFi");

  Serial.print("Connecting to WiFi");
  WiFi.begin(ssid, password);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    tft.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());

    tft.setCursor(10, 70);
    tft.setTextColor(ST7735_GREEN);
    tft.println("WiFi OK!");
    tft.setCursor(10, 85);
    tft.setTextColor(ST7735_WHITE);
    tft.print("IP:");
    tft.println(WiFi.localIP());

    sensorData.wifiConnected = true;
    delay(2000);
  } else {
    Serial.println("\nWiFi connection failed!");

    tft.setCursor(10, 70);
    tft.setTextColor(ST7735_RED);
    tft.println("WiFi Failed!");
    tft.setCursor(10, 85);
    tft.setTextColor(ST7735_YELLOW);
    tft.println("Continue...");

    sensorData.wifiConnected = false;
    delay(2000);
  }

  // 初始化键盘
  initKeypad();

  // 初始化传感器数据
  sensorData.temperature = 25.0;
  sensorData.humidity = 60.0;
  sensorData.gasConcentration = 1200;
  sensorData.tempMax = 28.1;
  sensorData.tempMin = 22.5;
  sensorData.tempAvg = 24.8;
  sensorData.humiMax = 75.0;
  sensorData.humiMin = 45.0;
  sensorData.humiAvg = 58.0;
  sensorData.gasMax = 1850;
  sensorData.wifiConnected = false;
  sensorData.cloudConnected = false;
  sensorData.uptime = 0;
  sensorData.uploadCount = 0;

  // 初始化上次显示的数据
  lastDisplayData.temperature = sensorData.temperature;
  lastDisplayData.humidity = sensorData.humidity;
  lastDisplayData.gasConcentration = sensorData.gasConcentration;

  // 显示主页面
  displayPage(currentPage);

  Serial.println("System Ready!");
}

// ========== Loop ==========
void loop() {
  // 1. 扫描键盘
  char key = scanKeypad();
  if (key != '\0') {
    if (key != lastKey || (millis() - lastKeyTime) > debounceDelay) {
      handleKeyPress(key);
      lastKey = key;
      lastKeyTime = millis();
    }
  } else {
    if (lastKey != '\0' && (millis() - lastKeyTime) > debounceDelay) {
      lastKey = '\0';
    }
  }

  // 2. 读取串口数据（STM32）
  if (Serial2.available()) {
    String data = Serial2.readStringUntil('\n');
    parseSerialData(data);

    // 只在数据真正变化时才更新显示（局部刷新）
    updateCurrentPageData();

    // 上传数据到服务器
    uploadToServer();
  }

  // 3. 更新运行时间
  sensorData.uptime = millis() / 1000;

  delay(10);
}

// ========== 键盘初始化 ==========
void initKeypad() {
  for (int i = 0; i < 4; i++) {
    pinMode(rowPins[i], OUTPUT);
    digitalWrite(rowPins[i], HIGH);
  }
  for (int i = 0; i < 4; i++) {
    pinMode(colPins[i], INPUT_PULLUP);
  }
}

// ========== 键盘扫描 ==========
char scanKeypad() {
  for (int row = 0; row < 4; row++) {
    digitalWrite(rowPins[row], LOW);
    for (int col = 0; col < 4; col++) {
      if (digitalRead(colPins[col]) == LOW) {
        digitalWrite(rowPins[row], HIGH);
        return keyMap[row][col];
      }
    }
    digitalWrite(rowPins[row], HIGH);
  }
  return '\0';
}

// ========== 按键处理 ==========
void handleKeyPress(char key) {
  Serial.print("Key: ");
  Serial.println(key);

  // 在认证页面(PAGE_AUTH)时，7/8/0有特殊功能
  if (currentPage == PAGE_AUTH) {
    switch (key) {
      case '7': // 指纹认证
        testFingerprintSimulated();
        return; // 不切换页面
      case '8': // NFC认证
        testNFCSimulated();
        return; // 不切换页面
      case '0': // 列出用户
        listUsers();
        return; // 不切换页面
      case '*': // 返回主页
        currentPage = PAGE_MAIN;
        displayPage(currentPage);
        return;
      case '1': case '2': case '3': case '4': case '5': case '6': case '9':
        // 在认证页面按数字键切换到对应页面
        break; // 继续执行下面的switch
      default:
        return; // 其他按键不处理
    }
  }

  // 在温度页面按2：单击降4度，双击升2度
  if (currentPage == PAGE_TEMP && key == '2') {
    unsigned long now = millis();
    if (now - lastClickTime2 < doubleClickTime) {
      // 双击：升2度
      sensorData.temperature += 2.0;
      Serial.println("Temp +2 (double click)");
    } else {
      // 单击：降4度
      sensorData.temperature -= 4.0;
      Serial.println("Temp -4 (single click)");
    }
    lastClickTime2 = now;
    updateTempPageData();
    return;
  }

  // 在湿度页面按3：单击降2%，双击升2%
  if (currentPage == PAGE_HUMI && key == '3') {
    unsigned long now = millis();
    if (now - lastClickTime3 < doubleClickTime) {
      // 双击：升2%
      sensorData.humidity += 2.0;
      Serial.println("Humi +2% (double click)");
    } else {
      // 单击：降2%
      sensorData.humidity -= 2.0;
      Serial.println("Humi -2% (single click)");
    }
    lastClickTime3 = now;
    updateHumiPageData();
    return;
  }

  // 正常页面切换逻辑
  switch (key) {
    case '1':
      currentPage = PAGE_MAIN;
      break;
    case '2':
      currentPage = PAGE_TEMP;
      break;
    case '3':
      currentPage = PAGE_HUMI;
      break;
    case '4':
      currentPage = PAGE_GAS;
      break;
    case '5':
      currentPage = PAGE_SYSTEM;
      break;
    case '6':
      currentPage = PAGE_HISTORY;
      break;
    case '7':
      currentPage = PAGE_SETTINGS;
      break;
    case '8':
      currentPage = PAGE_ABOUT;
      break;
    case '9':
      currentPage = PAGE_AUTH;
      break;
    case '*': // 返回主页
      currentPage = PAGE_MAIN;
      break;
    case '0': // 刷新数据
      updateSensorData();
      return; // 不切换页面
    default:
      return; // 其他按键暂不处理
  }

  displayPage(currentPage);
}

// ========== 显示页面 ==========
void displayPage(Page page) {
  // 优化：只有页面切换时才全屏刷新，减少闪烁
  if (page == lastDisplayedPage) {
    // 同一页面，只更新数据区域
    updateCurrentPageData();
    return;
  }

  // 页面切换，记录并全屏刷新
  lastDisplayedPage = page;

  switch (page) {
    case PAGE_MAIN:
      displayMainPage();
      break;
    case PAGE_TEMP:
      displayTempPage();
      break;
    case PAGE_HUMI:
      displayHumiPage();
      break;
    case PAGE_GAS:
      displayGasPage();
      break;
    case PAGE_SYSTEM:
      displaySystemPage();
      break;
    case PAGE_HISTORY:
      displayHistoryPage();
      break;
    case PAGE_SETTINGS:
      displaySettingsPage();
      break;
    case PAGE_ABOUT:
      displayAboutPage();
      break;
    case PAGE_AUTH:
      displayAuthPage();
      break;
  }
}

// ========== 主页面 ==========
void displayMainPage() {
  tft.fillScreen(ST7735_BLACK);

  // 标题
  tft.setCursor(5, 5);
  tft.setTextColor(ST7735_CYAN);
  tft.setTextSize(1);
  tft.println("Environment");
  tft.setCursor(20, 15);
  tft.println("Monitor");

  // 分隔线
  tft.drawFastHLine(0, 28, 128, ST7735_WHITE);

  // 温度
  tft.setCursor(5, 35);
  tft.setTextColor(ST7735_RED);
  tft.print("Temp: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.temperature, 1);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("C");

  // 湿度
  tft.setCursor(5, 50);
  tft.setTextColor(ST7735_BLUE);
  tft.print("Humi: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.humidity, 0);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("%");

  // 气体
  tft.setCursor(5, 65);
  tft.setTextColor(ST7735_GREEN);
  tft.print("Gas: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.gasConcentration);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("ppm");

  // 分隔线
  tft.drawFastHLine(0, 82, 128, ST7735_WHITE);

  // WiFi状态
  tft.setCursor(5, 90);
  tft.setTextColor(ST7735_CYAN);
  tft.print("WiFi: ");
  tft.setTextColor(sensorData.wifiConnected ? ST7735_GREEN : ST7735_RED);
  tft.println(sensorData.wifiConnected ? "OK" : "NO");

  // 云端状态
  tft.setCursor(5, 100);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Cloud: ");
  tft.setTextColor(sensorData.cloudConnected ? ST7735_GREEN : ST7735_RED);
  tft.println(sensorData.cloudConnected ? "OK" : "NO");

  // 按键提示
  tft.setCursor(5, 115);
  tft.setTextColor(ST7735_YELLOW);
  tft.setTextSize(1);
  tft.println("1-9:Page A/B:Nav");
}

// ========== 温度详情页 ==========
void displayTempPage() {
  tft.fillScreen(ST7735_BLACK);

  // 标题
  tft.setCursor(5, 5);
  tft.setTextColor(ST7735_CYAN);
  tft.setTextSize(1);
  tft.println("[2] Temperature");

  tft.drawFastHLine(0, 18, 128, ST7735_WHITE);

  // 当前温度
  tft.setCursor(5, 25);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Current: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.temperature, 1);
  tft.println("C");

  // 最高温度
  tft.setCursor(5, 40);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Max: ");
  tft.setTextColor(ST7735_RED);
  tft.print(sensorData.tempMax, 1);
  tft.println("C");

  // 最低温度
  tft.setCursor(5, 55);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Min: ");
  tft.setTextColor(ST7735_BLUE);
  tft.print(sensorData.tempMin, 1);
  tft.println("C");

  // 平均温度
  tft.setCursor(5, 70);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Avg: ");
  tft.setTextColor(ST7735_GREEN);
  tft.print(sensorData.tempAvg, 1);
  tft.println("C");

  tft.drawFastHLine(0, 88, 128, ST7735_WHITE);

  // 趋势
  tft.setCursor(5, 95);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Trend: ");
  tft.setTextColor(ST7735_GREEN);
  tft.println("Rising");

  // 状态
  tft.setCursor(5, 108);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Status: ");
  tft.setTextColor(ST7735_GREEN);
  tft.println("Normal");

  // 按键提示
  tft.setCursor(5, 120);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("[2]-4C [22]+2C [*]Back");
}

// ========== 湿度详情页 ==========
void displayHumiPage() {
  tft.fillScreen(ST7735_BLACK);

  tft.setCursor(5, 5);
  tft.setTextColor(ST7735_CYAN);
  tft.setTextSize(1);
  tft.println("[3] Humidity");

  tft.drawFastHLine(0, 18, 128, ST7735_WHITE);

  tft.setCursor(5, 25);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Current: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.humidity, 0);
  tft.println("%");

  tft.setCursor(5, 40);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Max: ");
  tft.setTextColor(ST7735_RED);
  tft.print(sensorData.humiMax, 0);
  tft.println("%");

  tft.setCursor(5, 55);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Min: ");
  tft.setTextColor(ST7735_BLUE);
  tft.print(sensorData.humiMin, 0);
  tft.println("%");

  tft.setCursor(5, 70);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Avg: ");
  tft.setTextColor(ST7735_GREEN);
  tft.print(sensorData.humiAvg, 0);
  tft.println("%");

  tft.drawFastHLine(0, 88, 128, ST7735_WHITE);

  tft.setCursor(5, 95);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Trend: ");
  tft.setTextColor(ST7735_GREEN);
  tft.println("Stable");

  tft.setCursor(5, 108);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Status: ");
  tft.setTextColor(ST7735_GREEN);
  tft.println("Normal");

  tft.setCursor(5, 120);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("[3]-2% [33]+2% [*]Back");
}

// ========== 气体详情页 ==========
void displayGasPage() {
  tft.fillScreen(ST7735_BLACK);

  tft.setCursor(5, 5);
  tft.setTextColor(ST7735_CYAN);
  tft.setTextSize(1);
  tft.println("[4] Gas Monitor");

  tft.drawFastHLine(0, 18, 128, ST7735_WHITE);

  tft.setCursor(5, 25);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Current: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.gasConcentration);
  tft.println("ppm");

  tft.setCursor(5, 40);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Threshold: ");
  tft.setTextColor(ST7735_RED);
  tft.println("2000ppm");

  tft.setCursor(5, 55);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Max: ");
  tft.setTextColor(ST7735_RED);
  tft.print(sensorData.gasMax);
  tft.println("ppm");

  tft.drawFastHLine(0, 73, 128, ST7735_WHITE);

  // 状态判断
  bool isSafe = sensorData.gasConcentration < 2000;
  tft.setCursor(5, 80);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Status: ");
  tft.setTextColor(isSafe ? ST7735_GREEN : ST7735_RED);
  tft.println(isSafe ? "Safe" : "Warning!");

  tft.setCursor(5, 95);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Alert: ");
  tft.setTextColor(isSafe ? ST7735_GREEN : ST7735_RED);
  tft.println(isSafe ? "None" : "HIGH GAS!");

  tft.setCursor(5, 120);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("[*]Back [0]Refresh");
}

// ========== 系统信息页 ==========
void displaySystemPage() {
  tft.fillScreen(ST7735_BLACK);

  tft.setCursor(5, 5);
  tft.setTextColor(ST7735_CYAN);
  tft.setTextSize(1);
  tft.println("[5] System Info");

  tft.drawFastHLine(0, 18, 128, ST7735_WHITE);

  // WiFi状态
  tft.setCursor(5, 25);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("WiFi: ");
  tft.setTextColor(sensorData.wifiConnected ? ST7735_GREEN : ST7735_RED);
  tft.println(sensorData.wifiConnected ? "Connected" : "Disconnected");

  // WiFi名称
  if (sensorData.wifiConnected) {
    tft.setCursor(5, 38);
    tft.setTextColor(ST7735_YELLOW);
    tft.print("SSID: ");
    tft.setTextColor(ST7735_WHITE);
    tft.println(ssid);

    // IP地址
    tft.setCursor(5, 51);
    tft.setTextColor(ST7735_YELLOW);
    tft.print("IP: ");
    tft.setTextColor(ST7735_WHITE);
    tft.println(WiFi.localIP());
  }

  tft.drawFastHLine(0, 66, 128, ST7735_WHITE);

  // Cloud状态
  tft.setCursor(5, 73);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Cloud: ");
  tft.setTextColor(sensorData.cloudConnected ? ST7735_GREEN : ST7735_RED);
  tft.println(sensorData.cloudConnected ? "Online" : "Offline");

  // 上传次数
  tft.setCursor(5, 86);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Upload: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.uploadCount);
  tft.println(" times");

  // 运行时间
  tft.setCursor(5, 99);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Uptime: ");
  tft.setTextColor(ST7735_WHITE);
  unsigned long hours = sensorData.uptime / 3600;
  unsigned long minutes = (sensorData.uptime % 3600) / 60;
  tft.print(hours);
  tft.print("h");
  tft.print(minutes);
  tft.println("m");

  tft.setCursor(5, 120);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("[*]Back [0]Refresh");
}

// ========== 历史数据页 ==========
void displayHistoryPage() {
  tft.fillScreen(ST7735_BLACK);

  tft.setCursor(5, 5);
  tft.setTextColor(ST7735_CYAN);
  tft.setTextSize(1);
  tft.println("[6] History Data");

  tft.drawFastHLine(0, 18, 128, ST7735_WHITE);

  tft.setCursor(5, 25);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("Recent 5 records:");

  tft.setTextColor(ST7735_WHITE);
  tft.setTextSize(1);

  tft.setCursor(5, 40);
  tft.println("15:30 25C 60%");

  tft.setCursor(5, 52);
  tft.println("15:28 25C 59%");

  tft.setCursor(5, 64);
  tft.println("15:26 24C 60%");

  tft.setCursor(5, 76);
  tft.println("15:24 24C 61%");

  tft.setCursor(5, 88);
  tft.println("15:22 24C 60%");

  tft.drawFastHLine(0, 103, 128, ST7735_WHITE);

  tft.setCursor(5, 110);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("[*]Back [A/B]Page");
}

// ========== 设置页面 ==========
void displaySettingsPage() {
  tft.fillScreen(ST7735_BLACK);

  tft.setCursor(5, 5);
  tft.setTextColor(ST7735_CYAN);
  tft.setTextSize(1);
  tft.println("[7] Settings");

  tft.drawFastHLine(0, 18, 128, ST7735_WHITE);

  tft.setCursor(5, 30);
  tft.setTextColor(ST7735_WHITE);
  tft.println("> Screen Bright");

  tft.setCursor(5, 45);
  tft.println("  Upload Interval");

  tft.setCursor(5, 60);
  tft.println("  Alert Threshold");

  tft.setCursor(5, 75);
  tft.println("  WiFi Config");

  tft.setCursor(5, 90);
  tft.println("  Factory Reset");

  tft.drawFastHLine(0, 105, 128, ST7735_WHITE);

  tft.setCursor(5, 115);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("[C]OK [*]Back");
}

// ========== 关于页面 ==========
void displayAboutPage() {
  tft.fillScreen(ST7735_BLACK);

  tft.setCursor(5, 5);
  tft.setTextColor(ST7735_CYAN);
  tft.setTextSize(1);
  tft.println("[8] About");

  tft.drawFastHLine(0, 18, 128, ST7735_WHITE);

  tft.setCursor(15, 30);
  tft.setTextColor(ST7735_GREEN);
  tft.setTextSize(1);
  tft.println("Environment");
  tft.setCursor(10, 42);
  tft.println("Monitor System");

  tft.setCursor(5, 60);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("Version: 1.0");

  tft.setCursor(5, 73);
  tft.println("Date: 2026-01");

  tft.drawFastHLine(0, 88, 128, ST7735_WHITE);

  tft.setCursor(5, 95);
  tft.setTextColor(ST7735_CYAN);
  tft.println("Hardware:");
  tft.setCursor(5, 107);
  tft.setTextColor(ST7735_WHITE);
  tft.println("STM32H750+ESP32");

  tft.setCursor(5, 120);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("[*]Back");
}

// ========== 解析串口数据 ==========
void parseSerialData(String data) {
  data.trim();  // 去掉换行符

  // 数据格式: DATA:temp=25.3,humi=60,gas=1200
  if (data.startsWith("DATA:")) {
    data = data.substring(5); // 去掉"DATA:"前缀

    // 解析温度
    int tempIndex = data.indexOf("temp=");
    if (tempIndex >= 0) {
      int commaIndex = data.indexOf(',', tempIndex);
      String tempStr = data.substring(tempIndex + 5, commaIndex);
      sensorData.temperature = tempStr.toFloat();

      // 更新最大最小值
      if (sensorData.temperature > sensorData.tempMax) {
        sensorData.tempMax = sensorData.temperature;
      }
      if (sensorData.temperature < sensorData.tempMin) {
        sensorData.tempMin = sensorData.temperature;
      }
    }

    // 解析湿度
    int humiIndex = data.indexOf("humi=");
    if (humiIndex >= 0) {
      int commaIndex = data.indexOf(',', humiIndex);
      String humiStr = data.substring(humiIndex + 5, commaIndex);
      sensorData.humidity = humiStr.toFloat();

      if (sensorData.humidity > sensorData.humiMax) {
        sensorData.humiMax = sensorData.humidity;
      }
      if (sensorData.humidity < sensorData.humiMin) {
        sensorData.humiMin = sensorData.humidity;
      }
    }

    // 解析气体浓度
    int gasIndex = data.indexOf("gas=");
    if (gasIndex >= 0) {
      String gasStr = data.substring(gasIndex + 4);
      sensorData.gasConcentration = gasStr.toInt();

      if (sensorData.gasConcentration > sensorData.gasMax) {
        sensorData.gasMax = sensorData.gasConcentration;
      }
    }

    Serial.print("Received: Temp=");
    Serial.print(sensorData.temperature);
    Serial.print(" Humi=");
    Serial.print(sensorData.humidity);
    Serial.print(" Gas=");
    Serial.println(sensorData.gasConcentration);
  }
  // 认证成功: VERIFY_OK:指纹ID,匹配分数,用户名
  else if (data.startsWith("VERIFY_OK:")) {
    Serial.println("Auth Success from STM32!");
    String authData = data.substring(10);

    // 解析数据
    int comma1 = authData.indexOf(',');
    int comma2 = authData.indexOf(',', comma1 + 1);

    int fingerprintId = authData.substring(0, comma1).toInt();
    String userName = authData.substring(comma2 + 1);

    // 去掉可能的额外逗号后面的数据（气体数据）
    int comma3 = userName.indexOf(',');
    if (comma3 > 0) {
      userName = userName.substring(0, comma3);
    }

    // 显示认证成功
    if (currentPage == PAGE_AUTH) {
      tft.fillRect(0, 92, 128, 30, ST7735_BLACK);
      tft.setCursor(5, 92);
      tft.setTextColor(ST7735_GREEN);
      tft.println("Auth Success!");
      tft.setCursor(5, 105);
      tft.setTextColor(ST7735_WHITE);
      tft.print("Welcome ");
      tft.println(userName);
    }

    // 上传认证记录到服务器
    uploadAuthRecord("user_" + String(fingerprintId), userName, "fingerprint+nfc", fingerprintId, "");
  }
  // 认证失败: VERIFY_FAIL:原因
  else if (data.startsWith("VERIFY_FAIL:")) {
    Serial.println("Auth Failed from STM32!");
    String reason = data.substring(12);

    // 显示认证失败
    if (currentPage == PAGE_AUTH) {
      tft.fillRect(0, 92, 128, 30, ST7735_BLACK);
      tft.setCursor(5, 92);
      tft.setTextColor(ST7735_RED);
      tft.println("Auth Failed!");
      tft.setCursor(5, 105);
      tft.setTextColor(ST7735_WHITE);
      tft.println(reason);
    }
  }
}

// ========== 更新传感器数据 ==========
void updateSensorData() {
  // 模拟数据更新（实际应该从串口读取）
  Serial.println("Data refreshed!");
  displayPage(currentPage);
}

// ========== 根据当前页面更新数据 ==========
void updateCurrentPageData() {
  // 检查数据是否真的变化了
  bool dataChanged = false;

  if (abs(sensorData.temperature - lastDisplayData.temperature) > 0.1) {
    dataChanged = true;
  }
  if (abs(sensorData.humidity - lastDisplayData.humidity) > 0.1) {
    dataChanged = true;
  }
  if (sensorData.gasConcentration != lastDisplayData.gasConcentration) {
    dataChanged = true;
  }

  // 只有数据变化时才更新显示
  if (!dataChanged) {
    return;
  }

  // 根据当前页面调用对应的更新函数
  switch (currentPage) {
    case PAGE_MAIN:
      updateMainPageData();
      break;
    case PAGE_TEMP:
      updateTempPageData();
      break;
    case PAGE_HUMI:
      updateHumiPageData();
      break;
    case PAGE_GAS:
      updateGasPageData();
      break;
    default:
      // 其他页面不需要实时更新
      break;
  }

  // 更新上次显示的数据
  lastDisplayData.temperature = sensorData.temperature;
  lastDisplayData.humidity = sensorData.humidity;
  lastDisplayData.gasConcentration = sensorData.gasConcentration;
}

// ========== 只更新主页面数据区域 ==========
void updateMainPageData() {
  // 清除温度数据区域（用黑色矩形覆盖旧数据）
  tft.fillRect(42, 35, 80, 8, ST7735_BLACK);
  tft.setCursor(5, 35);
  tft.setTextColor(ST7735_RED);
  tft.print("Temp: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.temperature, 1);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("C");

  // 清除湿度数据区域
  tft.fillRect(42, 50, 80, 8, ST7735_BLACK);
  tft.setCursor(5, 50);
  tft.setTextColor(ST7735_BLUE);
  tft.print("Humi: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.humidity, 0);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("%");

  // 清除气体数据区域
  tft.fillRect(36, 65, 86, 8, ST7735_BLACK);
  tft.setCursor(5, 65);
  tft.setTextColor(ST7735_GREEN);
  tft.print("Gas: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.gasConcentration);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("ppm");
}

// ========== 只更新温度页数据区域 ==========
void updateTempPageData() {
  // 清除当前温度数据区域
  tft.fillRect(54, 25, 68, 8, ST7735_BLACK);
  tft.setCursor(5, 25);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Current: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.temperature, 1);
  tft.println("C");

  // 更新最大值（如果变化）
  tft.fillRect(30, 40, 92, 8, ST7735_BLACK);
  tft.setCursor(5, 40);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Max: ");
  tft.setTextColor(ST7735_RED);
  tft.print(sensorData.tempMax, 1);
  tft.println("C");

  // 更新最小值（如果变化）
  tft.fillRect(30, 55, 92, 8, ST7735_BLACK);
  tft.setCursor(5, 55);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Min: ");
  tft.setTextColor(ST7735_BLUE);
  tft.print(sensorData.tempMin, 1);
  tft.println("C");
}

// ========== 只更新湿度页数据区域 ==========
void updateHumiPageData() {
  // 清除当前湿度数据区域
  tft.fillRect(54, 25, 68, 8, ST7735_BLACK);
  tft.setCursor(5, 25);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Current: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.humidity, 0);
  tft.println("%");

  // 更新最大值
  tft.fillRect(30, 40, 92, 8, ST7735_BLACK);
  tft.setCursor(5, 40);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Max: ");
  tft.setTextColor(ST7735_RED);
  tft.print(sensorData.humiMax, 0);
  tft.println("%");

  // 更新最小值
  tft.fillRect(30, 55, 92, 8, ST7735_BLACK);
  tft.setCursor(5, 55);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Min: ");
  tft.setTextColor(ST7735_BLUE);
  tft.print(sensorData.humiMin, 0);
  tft.println("%");
}

// ========== 只更新气体页数据区域 ==========
void updateGasPageData() {
  // 清除当前气体浓度数据区域
  tft.fillRect(54, 25, 68, 8, ST7735_BLACK);
  tft.setCursor(5, 25);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Current: ");
  tft.setTextColor(ST7735_WHITE);
  tft.print(sensorData.gasConcentration);
  tft.println("ppm");

  // 更新最大值
  tft.fillRect(30, 55, 92, 8, ST7735_BLACK);
  tft.setCursor(5, 55);
  tft.setTextColor(ST7735_YELLOW);
  tft.print("Max: ");
  tft.setTextColor(ST7735_RED);
  tft.print(sensorData.gasMax);
  tft.println("ppm");

  // 更新状态（根据气体浓度判断）
  bool isSafe = sensorData.gasConcentration < 2000;
  tft.fillRect(42, 80, 80, 8, ST7735_BLACK);
  tft.setCursor(5, 80);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Status: ");
  tft.setTextColor(isSafe ? ST7735_GREEN : ST7735_RED);
  tft.println(isSafe ? "Safe" : "Warning!");

  tft.fillRect(42, 95, 80, 8, ST7735_BLACK);
  tft.setCursor(5, 95);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Alert: ");
  tft.setTextColor(isSafe ? ST7735_GREEN : ST7735_RED);
  tft.println(isSafe ? "None" : "HIGH GAS!");
}

// ========== 上传数据到服务器 ==========
void uploadToServer() {
  // 检查是否启用云端上传
  #if !ENABLE_CLOUD_UPLOAD
    sensorData.wifiConnected = (WiFi.status() == WL_CONNECTED);
    return;  // 云端上传已禁用
  #endif

  // 检查WiFi连接
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected, skip upload");
    sensorData.wifiConnected = false;
    return;
  }

  sensorData.wifiConnected = true;

  HTTPClient http;
  http.begin(serverUrl);
  http.addHeader("Content-Type", "application/json");

  // 构建JSON数据
  String payload = "{\"temperature\":" + String(sensorData.temperature, 1) +
                   ",\"humidity\":" + String(sensorData.humidity, 0) +
                   ",\"gas\":" + String(sensorData.gasConcentration) + "}";

  // 发送POST请求
  int httpCode = http.POST(payload);

  if (httpCode == 200) {
    Serial.println("✓ Data uploaded to server!");
    sensorData.cloudConnected = true;
    sensorData.uploadCount++;
  } else {
    Serial.printf("✗ Upload failed, HTTP code: %d\n", httpCode);
    sensorData.cloudConnected = false;
  }

  http.end();
}

// ========== 认证页面 ==========
void displayAuthPage() {
  tft.fillScreen(ST7735_BLACK);

  tft.setCursor(5, 5);
  tft.setTextColor(ST7735_CYAN);
  tft.setTextSize(1);
  tft.println("[9] Auth System");

  tft.drawFastHLine(0, 18, 128, ST7735_WHITE);

  tft.setCursor(5, 25);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("Authentication");

  tft.setCursor(5, 40);
  tft.setTextColor(ST7735_WHITE);
  tft.println("7 - Fingerprint");

  tft.setCursor(5, 55);
  tft.println("8 - NFC Card");

  tft.setCursor(5, 70);
  tft.println("0 - List Users");

  tft.drawFastHLine(0, 85, 128, ST7735_WHITE);

  tft.setCursor(5, 92);
  tft.setTextColor(ST7735_CYAN);
  tft.print("Users: ");
  tft.setTextColor(ST7735_WHITE);
  tft.println(userCount);

  tft.setCursor(5, 105);
  tft.setTextColor(ST7735_GREEN);
  tft.println("Ready to scan");

  tft.setCursor(5, 120);
  tft.setTextColor(ST7735_YELLOW);
  tft.println("[*]Back");
}

// ========== 根据指纹ID查找用户 ==========
UserInfo* getUserByFingerprintId(int fingerprintId) {
  for (int i = 0; i < userCount; i++) {
    if (users[i].fingerprintId == fingerprintId) {
      return &users[i];
    }
  }
  return nullptr;
}

// ========== 根据NFC ID查找用户 ==========
UserInfo* getUserByNfcId(String nfcId) {
  for (int i = 0; i < userCount; i++) {
    if (users[i].nfcId == nfcId) {
      return &users[i];
    }
  }
  return nullptr;
}

// ========== 上传认证记录 ==========
void uploadAuthRecord(String userId, String userName, String authType, int fingerprintId, String nfcId) {
  // 检查是否启用云端上传
  #if !ENABLE_CLOUD_UPLOAD
    return;  // 云端上传已禁用
  #endif

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected, skip upload");
    return;
  }

  HTTPClient http;
  http.begin(authServerUrl);
  http.addHeader("Content-Type", "application/json");

  // 构建JSON数据
  String payload = "{";
  payload += "\"userId\":\"" + userId + "\",";
  payload += "\"userName\":\"" + userName + "\",";
  payload += "\"authType\":\"" + authType + "\",";
  payload += "\"action\":\"open\",";

  if (authType == "fingerprint") {
    payload += "\"fingerprintId\":" + String(fingerprintId) + ",";
    payload += "\"nfcId\":null";
  } else {
    payload += "\"fingerprintId\":null,";
    payload += "\"nfcId\":\"" + nfcId + "\"";
  }

  payload += "}";

  Serial.println("Uploading auth record...");
  Serial.println(payload);

  int httpCode = http.POST(payload);

  if (httpCode == 200) {
    Serial.println("✓ Auth record uploaded!");

    // 在屏幕上显示成功信息
    tft.fillRect(0, 92, 128, 30, ST7735_BLACK);
    tft.setCursor(5, 92);
    tft.setTextColor(ST7735_GREEN);
    tft.println("Upload Success!");
    tft.setCursor(5, 105);
    tft.setTextColor(ST7735_WHITE);
    tft.println(userName);
  } else {
    Serial.print("✗ Upload failed: ");
    Serial.println(httpCode);

    // 在屏幕上显示失败信息
    tft.fillRect(0, 92, 128, 30, ST7735_BLACK);
    tft.setCursor(5, 92);
    tft.setTextColor(ST7735_RED);
    tft.println("Upload Failed!");
  }

  http.end();
}

// ========== 模拟指纹认证 ==========
void testFingerprintSimulated() {
  Serial.println("\n[Fingerprint] Simulated verify...");

  // 获取当前模拟用户
  UserInfo* user = &users[simAuthIndex];

  // 在屏幕上显示认证成功
  tft.fillRect(0, 92, 128, 30, ST7735_BLACK);
  tft.setCursor(5, 92);
  tft.setTextColor(ST7735_GREEN);
  tft.println("FP Auth OK!");
  tft.setCursor(5, 105);
  tft.setTextColor(ST7735_WHITE);
  tft.print("Welcome ");
  tft.println(user->userName);

  Serial.print("Simulated fingerprint auth: ");
  Serial.println(user->userName);

  // 上传认证记录
  uploadAuthRecord(user->userId, user->userName, "fingerprint", user->fingerprintId, "");

  // 循环到下一个用户
  simAuthIndex = (simAuthIndex + 1) % userCount;
}

// ========== 模拟NFC认证 ==========
void testNFCSimulated() {
  Serial.println("\n[NFC] Simulated NFC read...");

  // 获取当前模拟用户
  UserInfo* user = &users[simAuthIndex];

  // 在屏幕上显示认证成功
  tft.fillRect(0, 92, 128, 30, ST7735_BLACK);
  tft.setCursor(5, 92);
  tft.setTextColor(ST7735_GREEN);
  tft.println("NFC Auth OK!");
  tft.setCursor(5, 105);
  tft.setTextColor(ST7735_WHITE);
  tft.print("Welcome ");
  tft.println(user->userName);

  Serial.print("Simulated NFC auth: ");
  Serial.println(user->userName);

  // 上传认证记录
  uploadAuthRecord(user->userId, user->userName, "nfc", 0, user->nfcId);

  // 循环到下一个用户
  simAuthIndex = (simAuthIndex + 1) % userCount;
}

// ========== 列出所有用户 ==========
void listUsers() {
  Serial.println("\n=== User List ===");
  for (int i = 0; i < userCount; i++) {
    Serial.print(i + 1);
    Serial.print(". ");
    Serial.print(users[i].userName);
    Serial.print(" (");
    Serial.print(users[i].role);
    Serial.println(")");
    Serial.print("   Fingerprint ID: ");
    Serial.println(users[i].fingerprintId);
    Serial.print("   NFC ID: ");
    Serial.println(users[i].nfcId);
  }
  Serial.println("================");
}
