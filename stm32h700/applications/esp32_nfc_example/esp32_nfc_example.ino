void setup() {
    Serial.begin(115200);
    delay(2000);
    Serial.println("\n=== ESP32-STM32 Control ===");
    Serial.println("Commands:");
    Serial.println("1 - PING");
    Serial.println("2 - GET_TEMP");
    Serial.println("3 - GET_HR");
    Serial.println("4 - SERVO_OPEN");
    Serial.println("5 - SERVO_CLOSE");
    Serial.println("6 - LED Red");
    Serial.println("7 - LED Green");
    Serial.println("8 - LED Blue");
    Serial.println("9 - LED Off");
    Serial.println("0 - Motor Test");
    Serial.println("a - FP_VERIFY (验证指纹)");
    Serial.println("b - FP_COUNT (指纹数量)");
    Serial.println("c - FP_ENROLL (录入指纹)");
    Serial.println("d - FP_DELETE (删除指纹)");
    Serial.println("e - NFC_READ_ID (读取NFC卡号)");      // 新增
    Serial.println("f - NFC_READ (读取NFC数据块)");       // 新增
    Serial.println("g - NFC_WRITE (写入NFC数据块)");      // 新增
    Serial.println("========================");

    Serial1.begin(115200, SERIAL_8N1, 16, 17);
    Serial.println("Serial1 Ready");

    delay(500);
    Serial.println("Sending PING...");
    Serial1.println("PING");
}

void loop() {
    // 接收STM32响应
    if (Serial1.available()) {
        String response = Serial1.readStringUntil('\n');
        Serial.print("STM32: ");
        Serial.println(response);

        // 解析指纹验证结果
        if (response.startsWith("FP:OK")) {
            // 指纹验证成功
            int id, score;
            if (sscanf(response.c_str(), "FP:OK,%d,%d", &id, &score) == 2) {
                Serial.printf("✓ 指纹验证成功! ID=%d, 匹配分数=%d\n", id, score);
                // 自动开门
                Serial.println("-> 自动开门...");
                Serial1.println("SERVO_OPEN:1");
                delay(3000);
                Serial1.println("SERVO_CLOSE:1");
            }
        }
        else if (response.startsWith("FP:FAIL")) {
            Serial.println("✗ 指纹验证失败!");
        }
        else if (response.startsWith("FP:COUNT")) {
            int count;
            if (sscanf(response.c_str(), "FP:COUNT,%d", &count) == 1) {
                Serial.printf("✓ 已录入指纹数量: %d\n", count);
            }
        }
        else if (response.startsWith("FP:ENROLL_OK")) {
            int id;
            if (sscanf(response.c_str(), "FP:ENROLL_OK,%d", &id) == 1) {
                Serial.printf("✓ 指纹录入成功! ID=%d\n", id);
            }
        }
        else if (response.startsWith("FP:DELETE_OK")) {
            int id;
            if (sscanf(response.c_str(), "FP:DELETE_OK,%d", &id) == 1) {
                Serial.printf("✓ 指纹删除成功! ID=%d\n", id);
            }
        }
        // ========== 新增NFC响应处理 ==========
        else if (response.startsWith("NFC:ID")) {
            // NFC卡号
            char card_id[32];
            if (sscanf(response.c_str(), "NFC:ID,%s", card_id) == 1) {
                Serial.printf("🎴 NFC卡号: %s\n", card_id);

                // 可以在这里添加卡号验证逻辑
                // 例如：检查卡号是否在白名单中
                Serial.println("-> 验证卡号...");
                // 如果验证通过，自动开门
                Serial.println("-> 卡号验证通过，自动开门...");
                Serial1.println("SERVO_OPEN:1");
                delay(3000);
                Serial1.println("SERVO_CLOSE:1");
            }
        }
        else if (response.startsWith("NFC:DATA")) {
            // NFC数据块
            char data[64];
            if (sscanf(response.c_str(), "NFC:DATA,%s", data) == 1) {
                Serial.printf("📄 NFC数据: %s\n", data);

                // 解析数据（例如：用户名、权限等）
                Serial.println("-> 解析用户信息...");
                // 这里可以添加数据解析逻辑
            }
        }
        else if (response.startsWith("NFC:WRITE_OK")) {
            Serial.println("✓ NFC数据写入成功!");
        }
        else if (response.startsWith("NFC:ERROR")) {
            Serial.println("✗ NFC操作失败!");
        }
        // ========================================
        else if (response.startsWith("HR:")) {
            // 心率数据
            int hr, spo2;
            if (sscanf(response.c_str(), "HR:%d,%d", &hr, &spo2) == 2) {
                Serial.printf("❤ 心率: %d bpm, 血氧: %d%%\n", hr, spo2);
            }
        }
        else if (response.startsWith("TEMP:")) {
            // 温湿度数据
            int temp, humi;
            if (sscanf(response.c_str(), "TEMP:%d,%d", &temp, &humi) == 2) {
                Serial.printf("🌡 温度: %d°C, 湿度: %d%%\n", temp, humi);
            }
        }
    }

    // 接收用户命令
    if (Serial.available()) {
        char cmd = Serial.read();

        switch(cmd) {
            case '1':
                Serial.println("\n-> PING");
                Serial1.println("PING");
                break;
            case '2':
                Serial.println("\n-> GET_TEMP");
                Serial1.println("GET_TEMP");
                break;
            case '3':
                Serial.println("\n-> GET_HR (请将手指放在MAX30102传感器上)");
                Serial1.println("GET_HR");
                break;
            case '4':
                Serial.println("\n-> SERVO_OPEN:1");
                Serial1.println("SERVO_OPEN:1");
                break;
            case '5':
                Serial.println("\n-> SERVO_CLOSE:1");
                Serial1.println("SERVO_CLOSE:1");
                break;
            case '6':
                Serial.println("\n-> LED Red");
                Serial1.println("LED_SET:1,0,0");
                break;
            case '7':
                Serial.println("\n-> LED Green");
                Serial1.println("LED_SET:0,1,0");
                break;
            case '8':
                Serial.println("\n-> LED Blue");
                Serial1.println("LED_SET:0,0,1");
                break;
            case '9':
                Serial.println("\n-> LED Off");
                Serial1.println("LED_SET:0,0,0");
                break;
            case '0':
                Serial.println("\n-> Motor Test");
                Serial1.println("MOTOR_CTRL:1,800");
                delay(2000);
                Serial1.println("MOTOR_CTRL:0,0");
                break;

            // ========== 指纹功能 ==========
            case 'a':
            case 'A':
                Serial.println("\n-> FP_VERIFY (请按压指纹)");
                Serial1.println("FP_VERIFY");
                break;

            case 'b':
            case 'B':
                Serial.println("\n-> FP_COUNT (查询指纹数量)");
                Serial1.println("FP_COUNT");
                break;

            case 'c':
            case 'C':
                {
                    Serial.println("\n-> FP_ENROLL (录入指纹)");
                    Serial.print("请输入指纹ID (0-99): ");
                    while (!Serial.available()) delay(10);
                    int id = Serial.parseInt();
                    Serial.println(id);

                    char cmd_buf[32];
                    snprintf(cmd_buf, sizeof(cmd_buf), "FP_ENROLL:%d", id);
                    Serial1.println(cmd_buf);
                    Serial.println("请按压手指两次...");
                }
                break;

            case 'd':
            case 'D':
                {
                    Serial.println("\n-> FP_DELETE (删除指纹)");
                    Serial.print("请输入要删除的指纹ID (0-99): ");
                    while (!Serial.available()) delay(10);
                    int id = Serial.parseInt();
                    Serial.println(id);

                    char cmd_buf[32];
                    snprintf(cmd_buf, sizeof(cmd_buf), "FP_DELETE:%d", id);
                    Serial1.println(cmd_buf);
                }
                break;

            // ========== 新增NFC功能 ==========
            case 'e':
            case 'E':
                Serial.println("\n-> NFC_READ_ID (请刷NFC卡)");
                Serial1.println("NFC_READ_ID");
                break;

            case 'f':
            case 'F':
                {
                    Serial.println("\n-> NFC_READ (读取数据块)");
                    Serial.print("请输入数据块号 (0-63): ");
                    while (!Serial.available()) delay(10);
                    int block = Serial.parseInt();
                    Serial.println(block);

                    char cmd_buf[32];
                    snprintf(cmd_buf, sizeof(cmd_buf), "NFC_READ:%d", block);
                    Serial1.println(cmd_buf);
                    Serial.println("请刷NFC卡...");
                }
                break;

            case 'g':
            case 'G':
                {
                    Serial.println("\n-> NFC_WRITE (写入数据块)");
                    Serial.print("请输入数据块号 (0-63): ");
                    while (!Serial.available()) delay(10);
                    int block = Serial.parseInt();
                    Serial.println(block);

                    Serial.print("请输入16字节数据 (32位十六进制): ");
                    while (!Serial.available()) delay(10);
                    String data = Serial.readStringUntil('\n');
                    data.trim();
                    Serial.println(data);

                    // 验证数据长度
                    if (data.length() != 32) {
                        Serial.println("✗ 错误: 数据必须是32位十六进制 (16字节)");
                        Serial.println("  示例: 00112233445566778899AABBCCDDEEFF");
                        break;
                    }

                    char cmd_buf[64];
                    snprintf(cmd_buf, sizeof(cmd_buf), "NFC_WRITE:%d,%s", block, data.c_str());
                    Serial1.println(cmd_buf);
                    Serial.println("请刷NFC卡...");
                }
                break;
        }
    }

    delay(10);
}
