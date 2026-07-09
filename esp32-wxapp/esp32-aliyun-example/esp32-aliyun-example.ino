/*
 * ESP32连接阿里云IoT平台示例
 * 功能：接收STM32传感器数据，上传到阿里云
 */

#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

// WiFi配置
const char* ssid = "你的WiFi名称";
const char* password = "你的WiFi密码";

// 阿里云IoT配置（需要在阿里云平台创建设备后获取）
const char* mqtt_server = "iot-xxx.mqtt.aliyuncs.com";  // MQTT服务器地址
const int mqtt_port = 1883;

// 设备三元组（从阿里云获取）
const char* productKey = "your_product_key";
const char* deviceName = "your_device_name";
const char* deviceSecret = "your_device_secret";

// MQTT客户端ID和用户名密码（根据阿里云规则生成）
String clientId;
String mqttUsername;
String mqttPassword;

// MQTT主题
String pubTopic;  // 发布主题（上传数据）
String subTopic;  // 订阅主题（接收指令）

WiFiClient espClient;
PubSubClient client(espClient);

// 传感器数据结构
struct SensorData {
  float temperature;
  float humidity;
  int gasConcentration;
} sensorData;

void setup() {
  Serial.begin(115200);
  Serial2.begin(115200, SERIAL_8N1, 18, 17);  // 接收STM32数据

  Serial.println("ESP32 Aliyun IoT Example");

  // 生成MQTT连接参数
  generateMqttParams();

  // 连接WiFi
  connectWiFi();

  // 配置MQTT
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(mqttCallback);

  // 连接阿里云
  connectAliyun();
}

void loop() {
  // 保持MQTT连接
  if (!client.connected()) {
    connectAliyun();
  }
  client.loop();

  // 读取STM32串口数据
  if (Serial2.available()) {
    String data = Serial2.readStringUntil('\n');
    parseSerialData(data);

    // 上传到阿里云
    uploadToAliyun();
  }

  delay(100);
}

// 连接WiFi
void connectWiFi() {
  Serial.print("Connecting to WiFi");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

// 生成MQTT连接参数（阿里云规则）
void generateMqttParams() {
  // ClientId格式：clientId + "|securemode=3,signmethod=hmacsha1|"
  clientId = String(deviceName) + "|securemode=3,signmethod=hmacsha1|";

  // Username格式：deviceName + "&" + productKey
  mqttUsername = String(deviceName) + "&" + String(productKey);

  // Password需要用HMAC-SHA1算法计算（这里简化处理）
  // 实际使用时需要正确计算，或使用阿里云SDK
  mqttPassword = "your_calculated_password";

  // 发布主题：/sys/{productKey}/{deviceName}/thing/event/property/post
  pubTopic = "/sys/" + String(productKey) + "/" + String(deviceName) + "/thing/event/property/post";

  // 订阅主题：/sys/{productKey}/{deviceName}/thing/service/property/set
  subTopic = "/sys/" + String(productKey) + "/" + String(deviceName) + "/thing/service/property/set";
}

// 连接阿里云IoT平台
void connectAliyun() {
  while (!client.connected()) {
    Serial.print("Connecting to Aliyun IoT...");

    if (client.connect(clientId.c_str(), mqttUsername.c_str(), mqttPassword.c_str())) {
      Serial.println("connected!");

      // 订阅主题
      client.subscribe(subTopic.c_str());
      Serial.println("Subscribed to: " + subTopic);
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" retrying in 5 seconds");
      delay(5000);
    }
  }
}

// MQTT消息回调（接收云端指令）
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");

  String message;
  for (int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  Serial.println(message);

  // 这里可以解析云端下发的指令
}

// 解析STM32串口数据
void parseSerialData(String data) {
  // 数据格式: DATA:temp=15,humi=52,gas=319
  if (data.startsWith("DATA:")) {
    data = data.substring(5);  // 去掉"DATA:"前缀

    int tempIndex = data.indexOf("temp=");
    int humiIndex = data.indexOf("humi=");
    int gasIndex = data.indexOf("gas=");

    if (tempIndex != -1 && humiIndex != -1 && gasIndex != -1) {
      // 提取温度
      int tempEnd = data.indexOf(',', tempIndex);
      String tempStr = data.substring(tempIndex + 5, tempEnd);
      sensorData.temperature = tempStr.toFloat();

      // 提取湿度
      int humiEnd = data.indexOf(',', humiIndex);
      String humiStr = data.substring(humiIndex + 5, humiEnd);
      sensorData.humidity = humiStr.toFloat();

      // 提取气体浓度
      String gasStr = data.substring(gasIndex + 4);
      sensorData.gasConcentration = gasStr.toInt();

      Serial.printf("Parsed: Temp=%.1f, Humi=%.1f, Gas=%d\n",
                    sensorData.temperature,
                    sensorData.humidity,
                    sensorData.gasConcentration);
    }
  }
}

// 上传数据到阿里云
void uploadToAliyun() {
  // 构建JSON数据（阿里云物模型格式）
  StaticJsonDocument<256> doc;
  doc["id"] = String(millis());
  doc["version"] = "1.0";

  JsonObject params = doc.createNestedObject("params");
  params["temperature"] = sensorData.temperature;
  params["humidity"] = sensorData.humidity;
  params["gas"] = sensorData.gasConcentration;

  doc["method"] = "thing.event.property.post";

  String payload;
  serializeJson(doc, payload);

  // 发布到阿里云
  if (client.publish(pubTopic.c_str(), payload.c_str())) {
    Serial.println("Data uploaded to Aliyun: " + payload);
  } else {
    Serial.println("Upload failed!");
  }
}
