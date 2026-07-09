/**
 * =========================================================================
 *  ESP32端完整示例程序 - 智能药箱用户认证系统
 * =========================================================================
 *  演示如何使用ESP32UserAuth类进行用户注册和验证
 * -------------------------------------------------------------------------
 *  作者：幽浮喵
 *  日期：2026-01-27
 *  平台：ESP32-S3 (Arduino Framework)
 * =========================================================================
 */

#include "ESP32_UserAuth.h"

/* 创建用户认证对象 */
ESP32UserAuth userAuth;

/* 系统状态 */
enum SystemState {
    STATE_IDLE,                 // 空闲状态
    STATE_REGISTER,             // 注册模式
    STATE_VERIFY,               // 验证模式
    STATE_MENU                  // 菜单显示
};

SystemState currentState = STATE_MENU;

/* 按键引脚定义（根据实际硬件修改） */
#define BUTTON_REGISTER_PIN     4       // 注册按钮
#define BUTTON_VERIFY_PIN       5       // 验证按钮
#define BUTTON_MENU_PIN         6       // 菜单按钮

/* LED引脚定义（根据实际硬件修改） */
#define LED_SUCCESS_PIN         2       // 成功指示灯（绿色）
#define LED_FAIL_PIN            15      // 失败指示灯（红色）
#define LED_BUSY_PIN            16      // 忙碌指示灯（黄色）

/* 舵机控制引脚（根据实际硬件修改） */
#define SERVO_PIN               13      // 舵机控制引脚

/* 用户数据库（简单示例，实际应用中应使用EEPROM或SD卡） */
#define MAX_USERS               10
UserInfo userDatabase[MAX_USERS];
uint8_t userCount = 0;

/* 函数声明 */
void setup();
void loop();
void showMenu();
void handleRegister();
void handleVerify();
void handleQuickVerify();
void handleDeleteUser();
void handleListUsers();
void handleReadNFC();
void handleFormatNFC();
void openBox();
void closeBox();
void indicateSuccess();
void indicateFail();
void indicateBusy(bool busy);
void sendCommandToSTM32(const String& cmd);

/**
 * @brief 初始化函数
 */
void setup() {
    // 初始化串口（用于调试）
    Serial.begin(115200);
    delay(1000);

    Serial.println("\n\n");
    Serial.println("========================================");
    Serial.println("  Smart Medicine Box - User Auth");
    Serial.println("  ESP32-S3 Controller");
    Serial.println("========================================");
    Serial.println("  Author: 幽浮喵");
    Serial.println("  Date  : 2026-01-27");
    Serial.println("========================================\n");

    // 初始化用户认证模块
    userAuth.begin();

    // 初始化按键引脚
    pinMode(BUTTON_REGISTER_PIN, INPUT_PULLUP);
    pinMode(BUTTON_VERIFY_PIN, INPUT_PULLUP);
    pinMode(BUTTON_MENU_PIN, INPUT_PULLUP);

    // 初始化LED引脚
    pinMode(LED_SUCCESS_PIN, OUTPUT);
    pinMode(LED_FAIL_PIN, OUTPUT);
    pinMode(LED_BUSY_PIN, OUTPUT);

    // 初始化舵机引脚
    pinMode(SERVO_PIN, OUTPUT);

    // 关闭所有LED
    digitalWrite(LED_SUCCESS_PIN, LOW);
    digitalWrite(LED_FAIL_PIN, LOW);
    digitalWrite(LED_BUSY_PIN, LOW);

    // 显示菜单
    showMenu();
}

/**
 * @brief 主循环函数
 */
void loop() {
    // 检查按键
    if (digitalRead(BUTTON_REGISTER_PIN) == LOW) {
        delay(50);  // 消抖
        if (digitalRead(BUTTON_REGISTER_PIN) == LOW) {
            handleRegister();
            while (digitalRead(BUTTON_REGISTER_PIN) == LOW);  // 等待释放
        }
    }

    if (digitalRead(BUTTON_VERIFY_PIN) == LOW) {
        delay(50);  // 消抖
        if (digitalRead(BUTTON_VERIFY_PIN) == LOW) {
            handleVerify();
            while (digitalRead(BUTTON_VERIFY_PIN) == LOW);  // 等待释放
        }
    }

    if (digitalRead(BUTTON_MENU_PIN) == LOW) {
        delay(50);  // 消抖
        if (digitalRead(BUTTON_MENU_PIN) == LOW) {
            showMenu();
            while (digitalRead(BUTTON_MENU_PIN) == LOW);  // 等待释放
        }
    }

    // 检查串口命令
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();

        if (cmd == "1" || cmd.equalsIgnoreCase("register")) {
            handleRegister();
        } else if (cmd == "2" || cmd.equalsIgnoreCase("verify")) {
            handleVerify();
        } else if (cmd == "3" || cmd.equalsIgnoreCase("quick")) {
            handleQuickVerify();
        } else if (cmd == "4" || cmd.equalsIgnoreCase("delete")) {
            handleDeleteUser();
        } else if (cmd == "5" || cmd.equalsIgnoreCase("list")) {
            handleListUsers();
        } else if (cmd == "6" || cmd.equalsIgnoreCase("read")) {
            handleReadNFC();
        } else if (cmd == "7" || cmd.equalsIgnoreCase("format")) {
            handleFormatNFC();
        } else if (cmd == "8" || cmd.equalsIgnoreCase("open")) {
            openBox();
        } else if (cmd == "9" || cmd.equalsIgnoreCase("close")) {
            closeBox();
        } else if (cmd == "0" || cmd.equalsIgnoreCase("menu")) {
            showMenu();
        } else {
            Serial.println("\n✗ Unknown command: " + cmd);
            Serial.println("Type '0' or 'menu' to show menu\n");
        }
    }

    delay(100);
}

/**
 * @brief 显示菜单
 */
void showMenu() {
    Serial.println("\n========================================");
    Serial.println("Main Menu");
    Serial.println("========================================");
    Serial.println("1. Register User (Fingerprint + NFC)");
    Serial.println("2. Verify User (Dual Authentication)");
    Serial.println("3. Quick Verify (Fingerprint Only)");
    Serial.println("4. Delete User");
    Serial.println("5. List All Users");
    Serial.println("6. Read NFC Card Info");
    Serial.println("7. Format NFC Card");
    Serial.println("8. Open Box (Manual)");
    Serial.println("9. Close Box (Manual)");
    Serial.println("0. Show Menu");
    Serial.println("========================================");
    Serial.println("Enter command number or name:");
    Serial.println("========================================\n");
}

/**
 * @brief 处理用户注册
 */
void handleRegister() {
    UserInfo newUser;
    RegisterResult result;

    Serial.println("\n>>> User Registration <<<\n");

    // 检查用户数量
    if (userCount >= MAX_USERS) {
        Serial.println("✗ User database is full!");
        Serial.println("  Please delete some users first.\n");
        indicateFail();
        return;
    }

    // 输入指纹ID
    Serial.print("Enter Fingerprint ID (0-99): ");
    while (!Serial.available());
    String input = Serial.readStringUntil('\n');
    newUser.fingerprintId = input.toInt();
    Serial.println(newUser.fingerprintId);

    // 检查ID是否已被占用
    for (int i = 0; i < userCount; i++) {
        if (userDatabase[i].fingerprintId == newUser.fingerprintId) {
            Serial.println("✗ Fingerprint ID already occupied!");
            Serial.println("  User: " + String(userDatabase[i].name) + "\n");
            indicateFail();
            return;
        }
    }

    // 输入用户姓名
    Serial.print("Enter User Name (max 15 chars): ");
    while (!Serial.available());
    input = Serial.readStringUntil('\n');
    input.trim();
    strncpy(newUser.name, input.c_str(), sizeof(newUser.name) - 1);
    newUser.name[sizeof(newUser.name) - 1] = '\0';
    Serial.println(newUser.name);

    // 输入权限级别
    Serial.print("Enter Permission (0xFF=Admin, 0x01=Normal, 0x00=Guest): ");
    while (!Serial.available());
    input = Serial.readStringUntil('\n');
    newUser.permission = strtol(input.c_str(), NULL, 0);
    Serial.println("0x" + String(newUser.permission, HEX));

    // 设置默认值
    newUser.maxAccessCount = 0;      // 无限制
    newUser.expireTimestamp = 0;     // 永久有效

    Serial.println();

    // 开始注册
    indicateBusy(true);
    result = userAuth.registerUser(newUser);
    indicateBusy(false);

    // 处理结果
    if (result == REGISTER_SUCCESS) {
        // 添加到用户数据库
        userDatabase[userCount] = newUser;
        userCount++;

        Serial.println("✓ User registered successfully!");
        Serial.println("  Total users: " + String(userCount) + "\n");
        indicateSuccess();
    } else {
        Serial.println("✗ Registration failed: " +
                      String(userAuth.registerResultToString(result)) + "\n");
        indicateFail();
    }
}

/**
 * @brief 处理用户验证
 */
void handleVerify() {
    AuthResultInfo resultInfo;
    AuthResult result;

    Serial.println("\n>>> User Verification <<<\n");

    // 开始验证
    indicateBusy(true);
    result = userAuth.verifyUser(resultInfo);
    indicateBusy(false);

    // 处理结果
    if (result == AUTH_SUCCESS) {
        Serial.println("✓ Verification successful!");
        Serial.println("  Welcome, " + String(resultInfo.userName) + "!");
        Serial.println("  Opening medicine box...\n");

        indicateSuccess();
        openBox();

        // 自动关闭（5秒后）
        delay(5000);
        closeBox();
    } else {
        Serial.println("✗ Verification failed: " +
                      String(userAuth.authResultToString(result)) + "\n");
        indicateFail();
    }
}

/**
 * @brief 处理快速验证（仅指纹）
 */
void handleQuickVerify() {
    AuthResultInfo resultInfo;
    AuthResult result;

    Serial.println("\n>>> Quick Verification (Fingerprint Only) <<<\n");

    // 开始验证
    indicateBusy(true);
    result = userAuth.verifyFingerprintOnly(resultInfo);
    indicateBusy(false);

    // 处理结果
    if (result == AUTH_SUCCESS) {
        Serial.println("✓ Fingerprint verified!");
        Serial.println("  ID: " + String(resultInfo.fingerprintId));
        Serial.println("  Score: " + String(resultInfo.matchScore));
        Serial.println("  Opening medicine box...\n");

        indicateSuccess();
        openBox();

        // 自动关闭（5秒后）
        delay(5000);
        closeBox();
    } else {
        Serial.println("✗ Verification failed: " +
                      String(userAuth.authResultToString(result)) + "\n");
        indicateFail();
    }
}

/**
 * @brief 处理删除用户
 */
void handleDeleteUser() {
    Serial.println("\n>>> Delete User <<<\n");

    // 输入指纹ID
    Serial.print("Enter Fingerprint ID to delete (0-99): ");
    while (!Serial.available());
    String input = Serial.readStringUntil('\n');
    uint8_t fingerprintId = input.toInt();
    Serial.println(fingerprintId);

    // 确认删除
    Serial.print("Are you sure? (y/n): ");
    while (!Serial.available());
    input = Serial.readStringUntil('\n');
    input.trim();
    Serial.println(input);

    if (input.equalsIgnoreCase("y") || input.equalsIgnoreCase("yes")) {
        indicateBusy(true);
        bool success = userAuth.deleteUser(fingerprintId);
        indicateBusy(false);

        if (success) {
            // 从用户数据库中删除
            for (int i = 0; i < userCount; i++) {
                if (userDatabase[i].fingerprintId == fingerprintId) {
                    // 移动后续用户
                    for (int j = i; j < userCount - 1; j++) {
                        userDatabase[j] = userDatabase[j + 1];
                    }
                    userCount--;
                    break;
                }
            }

            Serial.println("✓ User deleted successfully!\n");
            indicateSuccess();
        } else {
            Serial.println("✗ Failed to delete user\n");
            indicateFail();
        }
    } else {
        Serial.println("✗ Deletion cancelled\n");
    }
}

/**
 * @brief 处理列出所有用户
 */
void handleListUsers() {
    Serial.println("\n========================================");
    Serial.println("User List");
    Serial.println("========================================");

    if (userCount == 0) {
        Serial.println("No users registered.");
    } else {
        for (int i = 0; i < userCount; i++) {
            Serial.println("User " + String(i + 1) + ":");
            Serial.println("  ID        : " + String(userDatabase[i].fingerprintId));
            Serial.println("  Name      : " + String(userDatabase[i].name));
            Serial.println("  Permission: 0x" + String(userDatabase[i].permission, HEX));
            Serial.println();
        }
    }

    Serial.println("Total: " + String(userCount) + " users");
    Serial.println("========================================\n");
}

/**
 * @brief 处理读取NFC卡信息
 */
void handleReadNFC() {
    UserInfo userInfo;

    Serial.println("\n>>> Read NFC Card Info <<<\n");

    indicateBusy(true);
    bool success = userAuth.readNFCInfo(userInfo);
    indicateBusy(false);

    if (success) {
        Serial.println("✓ NFC card read successfully!\n");
        indicateSuccess();
    } else {
        Serial.println("✗ Failed to read NFC card\n");
        indicateFail();
    }
}

/**
 * @brief 处理格式化NFC卡
 */
void handleFormatNFC() {
    Serial.println("\n>>> Format NFC Card <<<\n");

    // 确认格式化
    Serial.print("This will erase all data! Are you sure? (y/n): ");
    while (!Serial.available());
    String input = Serial.readStringUntil('\n');
    input.trim();
    Serial.println(input);

    if (input.equalsIgnoreCase("y") || input.equalsIgnoreCase("yes")) {
        indicateBusy(true);
        bool success = userAuth.formatNFCCard();
        indicateBusy(false);

        if (success) {
            Serial.println("✓ NFC card formatted successfully!\n");
            indicateSuccess();
        } else {
            Serial.println("✗ Failed to format NFC card\n");
            indicateFail();
        }
    } else {
        Serial.println("✗ Format cancelled\n");
    }
}

/**
 * @brief 打开药箱
 */
void openBox() {
    Serial.println("[BOX] Opening...");

    // 发送舵机打开命令到STM32
    sendCommandToSTM32("SERVO_OPEN:90");

    // 或者直接控制舵机（如果ESP32直接连接舵机）
    // servoControl(90);  // 打开角度

    Serial.println("[BOX] Opened!\n");
}

/**
 * @brief 关闭药箱
 */
void closeBox() {
    Serial.println("[BOX] Closing...");

    // 发送舵机关闭命令到STM32
    sendCommandToSTM32("SERVO_CLOSE:0");

    // 或者直接控制舵机（如果ESP32直接连接舵机）
    // servoControl(0);  // 关闭角度

    Serial.println("[BOX] Closed!\n");
}

/**
 * @brief 指示成功（绿灯闪烁）
 */
void indicateSuccess() {
    for (int i = 0; i < 3; i++) {
        digitalWrite(LED_SUCCESS_PIN, HIGH);
        delay(200);
        digitalWrite(LED_SUCCESS_PIN, LOW);
        delay(200);
    }
}

/**
 * @brief 指示失败（红灯闪烁）
 */
void indicateFail() {
    for (int i = 0; i < 3; i++) {
        digitalWrite(LED_FAIL_PIN, HIGH);
        delay(200);
        digitalWrite(LED_FAIL_PIN, LOW);
        delay(200);
    }
}

/**
 * @brief 指示忙碌状态（黄灯常亮/熄灭）
 */
void indicateBusy(bool busy) {
    digitalWrite(LED_BUSY_PIN, busy ? HIGH : LOW);
}

/**
 * @brief 发送命令到STM32
 */
void sendCommandToSTM32(const String& cmd) {
    // 通过UART发送命令到STM32
    // 这里假设使用Serial1与STM32通信
    // 实际应用中应使用userAuth内部的串口
    Serial.println("[ESP32] Sending to STM32: " + cmd);
    // STM32_SERIAL.println(cmd);
}
