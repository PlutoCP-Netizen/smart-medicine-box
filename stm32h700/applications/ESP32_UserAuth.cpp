/**
 * =========================================================================
 *  ESP32端用户认证模块 - 实现
 * =========================================================================
 *  与STM32通信，实现用户注册和验证功能
 * -------------------------------------------------------------------------
 *  作者：幽浮喵
 *  日期：2026-01-27
 *  平台：ESP32-S3 (Arduino Framework)
 * =========================================================================
 */

#include "ESP32_UserAuth.h"

/**
 * @brief 构造函数
 */
ESP32UserAuth::ESP32UserAuth() {
    // 构造函数为空
}

/**
 * @brief 初始化
 */
void ESP32UserAuth::begin() {
    // 初始化与STM32通信的串口
    STM32_SERIAL.begin(STM32_BAUD_RATE, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);

    Serial.println("\n========================================");
    Serial.println("ESP32 User Auth Module Initialized");
    Serial.println("========================================");
    Serial.println("STM32 Serial: UART1");
    Serial.println("Baud Rate   : 115200");
    Serial.println("RX Pin      : " + String(STM32_RX_PIN));
    Serial.println("TX Pin      : " + String(STM32_TX_PIN));
    Serial.println("========================================\n");

    delay(100);
}

/**
 * @brief 用户注册（指纹+NFC卡绑定）
 */
RegisterResult ESP32UserAuth::registerUser(const UserInfo& userInfo) {
    String response;

    Serial.println("\n========================================");
    Serial.println("User Registration - Fingerprint + NFC");
    Serial.println("========================================");
    Serial.println("Fingerprint ID: " + String(userInfo.fingerprintId));
    Serial.println("User Name     : " + String(userInfo.name));
    Serial.println("Permission    : 0x" + String(userInfo.permission, HEX));
    Serial.println("========================================\n");

    // 步骤1: 录入指纹
    Serial.println("[ESP32] Step 1/3: Enrolling fingerprint...");
    Serial.println("[ESP32] Please press your finger on the sensor...");

    String cmd = "FP_ENROLL:" + String(userInfo.fingerprintId);
    sendCommand(cmd);

    response = waitResponse(FP_WAIT_TIMEOUT);
    if (response.length() == 0) {
        Serial.println("[ESP32] ✗ Timeout waiting for fingerprint enrollment");
        return REGISTER_FAIL_TIMEOUT;
    }

    if (!parseResponse(response, "FP:ENROLL_OK")) {
        Serial.println("[ESP32] ✗ Fingerprint enrollment failed");
        Serial.println("[ESP32]   Response: " + response);
        return REGISTER_FAIL_FINGERPRINT;
    }

    Serial.println("[ESP32] ✓ Fingerprint enrolled successfully!\n");
    delay(500);

    // 步骤2: 写入指纹ID到NFC卡（块4）
    Serial.println("[ESP32] Step 2/3: Writing fingerprint ID to NFC card...");
    Serial.println("[ESP32] Please present your NFC card...");

    // 构造数据：指纹ID + 15字节填充
    String data = intToHex(userInfo.fingerprintId, 1);
    for (int i = 0; i < 15; i++) {
        data += "00";
    }

    cmd = "NFC_WRITE:4," + data;
    sendCommand(cmd);

    response = waitResponse(NFC_WAIT_TIMEOUT);
    if (response.length() == 0) {
        Serial.println("[ESP32] ✗ Timeout waiting for NFC write");
        // 删除已录入的指纹
        deleteUser(userInfo.fingerprintId);
        return REGISTER_FAIL_TIMEOUT;
    }

    if (!parseResponse(response, "NFC:WRITE_OK")) {
        Serial.println("[ESP32] ✗ NFC write failed (block 4)");
        Serial.println("[ESP32]   Response: " + response);
        // 删除已录入的指纹
        deleteUser(userInfo.fingerprintId);
        return REGISTER_FAIL_NFC_WRITE;
    }

    Serial.println("[ESP32] ✓ Fingerprint ID written to NFC card!\n");
    delay(500);

    // 步骤3: 写入用户姓名到NFC卡（块5）
    Serial.println("[ESP32] Step 3/3: Writing user name to NFC card...");

    // 构造数据：用户姓名（16字节）
    data = "";
    for (int i = 0; i < 16; i++) {
        if (i < strlen(userInfo.name)) {
            data += intToHex(userInfo.name[i], 1);
        } else {
            data += "00";
        }
    }

    cmd = "NFC_WRITE:5," + data;
    sendCommand(cmd);

    response = waitResponse(NFC_WAIT_TIMEOUT);
    if (response.length() == 0) {
        Serial.println("[ESP32] ✗ Timeout waiting for NFC write");
        return REGISTER_FAIL_TIMEOUT;
    }

    if (!parseResponse(response, "NFC:WRITE_OK")) {
        Serial.println("[ESP32] ✗ NFC write failed (block 5)");
        Serial.println("[ESP32]   Response: " + response);
        return REGISTER_FAIL_NFC_WRITE;
    }

    Serial.println("[ESP32] ✓ User name written to NFC card!\n");

    // 打印注册结果
    Serial.println("========================================");
    Serial.println("Registration Completed Successfully!");
    Serial.println("========================================");
    Serial.println("User Name     : " + String(userInfo.name));
    Serial.println("Fingerprint ID: " + String(userInfo.fingerprintId));
    Serial.println("Permission    : 0x" + String(userInfo.permission, HEX));
    Serial.println("========================================\n");

    return REGISTER_SUCCESS;
}

/**
 * @brief 用户验证（指纹+NFC卡双重验证）
 */
AuthResult ESP32UserAuth::verifyUser(AuthResultInfo& resultInfo) {
    String response;

    // 初始化结果信息
    memset(&resultInfo, 0, sizeof(AuthResultInfo));

    Serial.println("\n========================================");
    Serial.println("User Verification - Fingerprint + NFC");
    Serial.println("========================================\n");

    // 步骤1: 读取NFC卡中的指纹ID
    Serial.println("[ESP32] Step 1/2: Reading NFC card...");
    Serial.println("[ESP32] Please present your NFC card...");

    sendCommand("NFC_READ:4");

    response = waitResponse(NFC_WAIT_TIMEOUT);
    if (response.length() == 0) {
        Serial.println("[ESP32] ✗ Timeout waiting for NFC read");
        resultInfo.result = AUTH_FAIL_TIMEOUT;
        return AUTH_FAIL_TIMEOUT;
    }

    if (!parseResponse(response, "NFC:DATA,")) {
        Serial.println("[ESP32] ✗ NFC read failed");
        Serial.println("[ESP32]   Response: " + response);
        resultInfo.result = AUTH_FAIL_NFC_READ;
        return AUTH_FAIL_NFC_READ;
    }

    // 提取指纹ID（前2个字符）
    String nfcData = response.substring(9); // 跳过"NFC:DATA,"
    uint8_t nfcFingerprintId = hexToInt(nfcData.substring(0, 2));

    Serial.println("[ESP32] ✓ NFC card read successfully");
    Serial.println("[ESP32]   Expected Fingerprint ID: " + String(nfcFingerprintId) + "\n");
    delay(500);

    // 步骤2: 验证指纹
    Serial.println("[ESP32] Step 2/2: Verifying fingerprint...");
    Serial.println("[ESP32] Please press your finger on the sensor...");

    sendCommand("FP_VERIFY");

    response = waitResponse(FP_WAIT_TIMEOUT);
    if (response.length() == 0) {
        Serial.println("[ESP32] ✗ Timeout waiting for fingerprint verification");
        resultInfo.result = AUTH_FAIL_TIMEOUT;
        return AUTH_FAIL_TIMEOUT;
    }

    if (!parseResponse(response, "FP:OK,")) {
        Serial.println("[ESP32] ✗ Fingerprint verification failed");
        Serial.println("[ESP32]   Response: " + response);
        resultInfo.result = AUTH_FAIL_FINGERPRINT;
        return AUTH_FAIL_FINGERPRINT;
    }

    // 解析指纹验证结果：FP:OK,id,score
    int firstComma = response.indexOf(',');
    int secondComma = response.indexOf(',', firstComma + 1);

    uint8_t verifiedId = response.substring(firstComma + 1, secondComma).toInt();
    uint16_t matchScore = response.substring(secondComma + 1).toInt();

    Serial.println("[ESP32] ✓ Fingerprint verified");
    Serial.println("[ESP32]   ID: " + String(verifiedId) + ", Score: " + String(matchScore));

    // 步骤3: 比对指纹ID
    if (nfcFingerprintId != verifiedId) {
        Serial.println("[ESP32] ✗ Fingerprint ID mismatch!");
        Serial.println("[ESP32]    Expected: " + String(nfcFingerprintId) +
                      ", Got: " + String(verifiedId) + "\n");

        resultInfo.result = AUTH_FAIL_ID_MISMATCH;
        resultInfo.fingerprintId = verifiedId;
        resultInfo.matchScore = matchScore;
        return AUTH_FAIL_ID_MISMATCH;
    }

    Serial.println("[ESP32] ✓ Fingerprint ID matched!\n");

    // 读取用户姓名（可选）
    sendCommand("NFC_READ:5");
    response = waitResponse(NFC_WAIT_TIMEOUT);
    if (parseResponse(response, "NFC:DATA,")) {
        String nameData = response.substring(9);
        // 解析用户姓名
        for (int i = 0; i < 16 && i < nameData.length() / 2; i++) {
            uint8_t ch = hexToInt(nameData.substring(i * 2, i * 2 + 2));
            if (ch != 0) {
                resultInfo.userName[i] = ch;
            } else {
                break;
            }
        }
    }

    // 打印验证成功信息
    Serial.println("========================================");
    Serial.println("Verification Successful!");
    Serial.println("========================================");
    if (strlen(resultInfo.userName) > 0) {
        Serial.println("User Name     : " + String(resultInfo.userName));
    }
    Serial.println("Fingerprint ID: " + String(verifiedId));
    Serial.println("Match Score   : " + String(matchScore));
    Serial.println("========================================\n");

    // 填充结果信息
    resultInfo.result = AUTH_SUCCESS;
    resultInfo.fingerprintId = verifiedId;
    resultInfo.matchScore = matchScore;

    return AUTH_SUCCESS;
}

/**
 * @brief 快速验证（仅验证指纹）
 */
AuthResult ESP32UserAuth::verifyFingerprintOnly(AuthResultInfo& resultInfo) {
    String response;

    // 初始化结果信息
    memset(&resultInfo, 0, sizeof(AuthResultInfo));

    Serial.println("\n========================================");
    Serial.println("Quick Verification - Fingerprint Only");
    Serial.println("========================================\n");

    Serial.println("[ESP32] Please press your finger on the sensor...");

    sendCommand("FP_VERIFY");

    response = waitResponse(FP_WAIT_TIMEOUT);
    if (response.length() == 0) {
        Serial.println("[ESP32] ✗ Timeout waiting for fingerprint verification");
        resultInfo.result = AUTH_FAIL_TIMEOUT;
        return AUTH_FAIL_TIMEOUT;
    }

    if (!parseResponse(response, "FP:OK,")) {
        Serial.println("[ESP32] ✗ Fingerprint verification failed");
        Serial.println("[ESP32]   Response: " + response);
        resultInfo.result = AUTH_FAIL_FINGERPRINT;
        return AUTH_FAIL_FINGERPRINT;
    }

    // 解析指纹验证结果：FP:OK,id,score
    int firstComma = response.indexOf(',');
    int secondComma = response.indexOf(',', firstComma + 1);

    uint8_t verifiedId = response.substring(firstComma + 1, secondComma).toInt();
    uint16_t matchScore = response.substring(secondComma + 1).toInt();

    Serial.println("[ESP32] ✓ Fingerprint verified!");
    Serial.println("[ESP32]    ID: " + String(verifiedId) + ", Score: " + String(matchScore) + "\n");

    // 填充结果信息
    resultInfo.result = AUTH_SUCCESS;
    resultInfo.fingerprintId = verifiedId;
    resultInfo.matchScore = matchScore;

    return AUTH_SUCCESS;
}

/**
 * @brief 删除用户
 */
bool ESP32UserAuth::deleteUser(uint8_t fingerprintId) {
    String response;

    Serial.println("\n========================================");
    Serial.println("User Deletion");
    Serial.println("========================================");
    Serial.println("Fingerprint ID: " + String(fingerprintId));
    Serial.println("========================================\n");

    // 删除指纹
    Serial.println("[ESP32] Deleting fingerprint...");

    String cmd = "FP_DELETE:" + String(fingerprintId);
    sendCommand(cmd);

    response = waitResponse(RESPONSE_TIMEOUT);
    if (response.length() == 0 || !parseResponse(response, "FP:DELETE_OK")) {
        Serial.println("[ESP32] ✗ Failed to delete fingerprint");
        return false;
    }

    Serial.println("[ESP32] ✓ Fingerprint deleted\n");

    Serial.println("========================================");
    Serial.println("User Deleted Successfully!");
    Serial.println("========================================\n");

    return true;
}

/**
 * @brief 读取NFC卡信息
 */
bool ESP32UserAuth::readNFCInfo(UserInfo& userInfo) {
    String response;

    Serial.println("\n[ESP32] Please present your NFC card...\n");

    // 读取卡号
    sendCommand("NFC_READ_ID");
    response = waitResponse(NFC_WAIT_TIMEOUT);
    if (response.length() == 0 || !parseResponse(response, "NFC:ID,")) {
        Serial.println("[ESP32] ✗ Failed to read NFC card ID");
        return false;
    }

    String cardId = response.substring(7);
    Serial.println("[ESP32] Card ID: " + cardId);

    // 读取指纹ID（块4）
    sendCommand("NFC_READ:4");
    response = waitResponse(NFC_WAIT_TIMEOUT);
    if (response.length() == 0 || !parseResponse(response, "NFC:DATA,")) {
        Serial.println("[ESP32] ✗ Failed to read fingerprint ID");
        return false;
    }

    String data = response.substring(9);
    userInfo.fingerprintId = hexToInt(data.substring(0, 2));
    Serial.println("[ESP32] Fingerprint ID: " + String(userInfo.fingerprintId));

    // 读取用户姓名（块5）
    sendCommand("NFC_READ:5");
    response = waitResponse(NFC_WAIT_TIMEOUT);
    if (response.length() == 0 || !parseResponse(response, "NFC:DATA,")) {
        Serial.println("[ESP32] ✗ Failed to read user name");
        return false;
    }

    data = response.substring(9);
    memset(userInfo.name, 0, sizeof(userInfo.name));
    for (int i = 0; i < 16 && i < data.length() / 2; i++) {
        uint8_t ch = hexToInt(data.substring(i * 2, i * 2 + 2));
        if (ch != 0) {
            userInfo.name[i] = ch;
        } else {
            break;
        }
    }
    Serial.println("[ESP32] User Name: " + String(userInfo.name));

    Serial.println();
    return true;
}

/**
 * @brief 格式化NFC卡
 */
bool ESP32UserAuth::formatNFCCard() {
    Serial.println("\n[WARNING] This will erase all user data on the NFC card!");
    Serial.println("[ESP32] Please present the NFC card to format...\n");

    delay(1000);

    // 清除块4-7
    for (int block = 4; block <= 7; block++) {
        String data = "";
        for (int i = 0; i < 16; i++) {
            data += "00";
        }

        String cmd = "NFC_WRITE:" + String(block) + "," + data;
        sendCommand(cmd);

        String response = waitResponse(NFC_WAIT_TIMEOUT);
        if (response.length() == 0 || !parseResponse(response, "NFC:WRITE_OK")) {
            Serial.println("[ESP32] ✗ Failed to format block " + String(block));
            return false;
        }

        delay(100);
    }

    Serial.println("[ESP32] ✓ NFC card formatted successfully!\n");
    return true;
}

/**
 * @brief 获取认证结果描述字符串
 */
const char* ESP32UserAuth::authResultToString(AuthResult result) {
    switch (result) {
        case AUTH_SUCCESS:
            return "Success";
        case AUTH_FAIL_NFC_READ:
            return "NFC Read Failed";
        case AUTH_FAIL_FINGERPRINT:
            return "Fingerprint Verification Failed";
        case AUTH_FAIL_ID_MISMATCH:
            return "ID Mismatch";
        case AUTH_FAIL_PERMISSION_DENIED:
            return "Permission Denied";
        case AUTH_FAIL_TIMEOUT:
            return "Timeout";
        default:
            return "Unknown Error";
    }
}

/**
 * @brief 获取注册结果描述字符串
 */
const char* ESP32UserAuth::registerResultToString(RegisterResult result) {
    switch (result) {
        case REGISTER_SUCCESS:
            return "Success";
        case REGISTER_FAIL_FINGERPRINT:
            return "Fingerprint Enrollment Failed";
        case REGISTER_FAIL_NFC_WRITE:
            return "NFC Write Failed";
        case REGISTER_FAIL_TIMEOUT:
            return "Timeout";
        default:
            return "Unknown Error";
    }
}

/* ========================================
 * 私有函数实现
 * ======================================== */

/**
 * @brief 发送命令到STM32
 */
void ESP32UserAuth::sendCommand(const String& cmd) {
    STM32_SERIAL.println(cmd);
    Serial.println("[ESP32] TX: " + cmd);
}

/**
 * @brief 等待STM32响应
 */
String ESP32UserAuth::waitResponse(uint32_t timeout) {
    uint32_t startTime = millis();
    String response = "";

    while (millis() - startTime < timeout) {
        if (STM32_SERIAL.available()) {
            char c = STM32_SERIAL.read();
            if (c == '\n' || c == '\r') {
                if (response.length() > 0) {
                    Serial.println("[ESP32] RX: " + response);
                    return response;
                }
            } else {
                response += c;
            }
        }
        delay(10);
    }

    return "";  // 超时返回空字符串
}

/**
 * @brief 解析响应字符串
 */
bool ESP32UserAuth::parseResponse(const String& response, const String& prefix) {
    return response.startsWith(prefix);
}

/**
 * @brief 从十六进制字符串转换为整数
 */
uint32_t ESP32UserAuth::hexToInt(const String& hexStr) {
    uint32_t value = 0;
    for (int i = 0; i < hexStr.length(); i++) {
        char c = hexStr.charAt(i);
        value *= 16;
        if (c >= '0' && c <= '9') {
            value += c - '0';
        } else if (c >= 'A' && c <= 'F') {
            value += c - 'A' + 10;
        } else if (c >= 'a' && c <= 'f') {
            value += c - 'a' + 10;
        }
    }
    return value;
}

/**
 * @brief 从整数转换为十六进制字符串
 */
String ESP32UserAuth::intToHex(uint32_t value, uint8_t length) {
    String hexStr = "";
    for (int i = length - 1; i >= 0; i--) {
        uint8_t byte = (value >> (i * 8)) & 0xFF;
        if (byte < 0x10) {
            hexStr += "0";
        }
        hexStr += String(byte, HEX);
    }
    hexStr.toUpperCase();
    return hexStr;
}
