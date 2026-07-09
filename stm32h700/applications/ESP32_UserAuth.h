/**
 * =========================================================================
 *  ESP32端用户认证模块 - 参考实现
 * =========================================================================
 *  与STM32通信，实现用户注册和验证功能
 * -------------------------------------------------------------------------
 *  作者：幽浮喵
 *  日期：2026-01-27
 *  平台：ESP32-S3 (Arduino Framework)
 * =========================================================================
 */

#ifndef __ESP32_USER_AUTH_H__
#define __ESP32_USER_AUTH_H__

#include <Arduino.h>

/* 串口配置 */
#define STM32_SERIAL        Serial1         // 与STM32通信的串口（UART5）
#define STM32_BAUD_RATE     115200          // 波特率
#define STM32_RX_PIN        18              // RX引脚（根据实际硬件修改）
#define STM32_TX_PIN        17              // TX引脚（根据实际硬件修改）

/* 超时配置 */
#define RESPONSE_TIMEOUT    5000            // 响应超时时间（毫秒）
#define NFC_WAIT_TIMEOUT    10000           // NFC刷卡等待超时（毫秒）
#define FP_WAIT_TIMEOUT     15000           // 指纹等待超时（毫秒）

/* 认证结果枚举 */
enum AuthResult {
    AUTH_SUCCESS = 0,                       // 认证成功
    AUTH_FAIL_NFC_READ,                     // NFC读取失败
    AUTH_FAIL_FINGERPRINT,                  // 指纹验证失败
    AUTH_FAIL_ID_MISMATCH,                  // ID不匹配
    AUTH_FAIL_PERMISSION_DENIED,            // 权限不足
    AUTH_FAIL_TIMEOUT,                      // 超时
    AUTH_FAIL_UNKNOWN                       // 未知错误
};

/* 注册结果枚举 */
enum RegisterResult {
    REGISTER_SUCCESS = 0,                   // 注册成功
    REGISTER_FAIL_FINGERPRINT,              // 指纹录入失败
    REGISTER_FAIL_NFC_WRITE,                // NFC写入失败
    REGISTER_FAIL_TIMEOUT,                  // 超时
    REGISTER_FAIL_UNKNOWN                   // 未知错误
};

/* 用户信息结构 */
struct UserInfo {
    uint8_t fingerprintId;                  // 指纹ID
    char name[16];                          // 用户姓名
    uint8_t permission;                     // 权限级别
    uint8_t maxAccessCount;                 // 最大访问次数
    uint32_t expireTimestamp;               // 过期时间戳
};

/* 验证结果详细信息 */
struct AuthResultInfo {
    AuthResult result;                      // 认证结果
    uint8_t fingerprintId;                  // 指纹ID
    uint16_t matchScore;                    // 匹配得分
    char userName[16];                      // 用户姓名
    uint8_t permission;                     // 权限级别
};

/* ESP32用户认证类 */
class ESP32UserAuth {
public:
    /**
     * @brief 构造函数
     */
    ESP32UserAuth();

    /**
     * @brief 初始化
     */
    void begin();

    /**
     * @brief 用户注册（指纹+NFC卡绑定）
     * @param userInfo 用户信息
     * @return RegisterResult 注册结果
     */
    RegisterResult registerUser(const UserInfo& userInfo);

    /**
     * @brief 用户验证（指纹+NFC卡双重验证）
     * @param resultInfo 验证结果详细信息（输出）
     * @return AuthResult 验证结果
     */
    AuthResult verifyUser(AuthResultInfo& resultInfo);

    /**
     * @brief 快速验证（仅验证指纹）
     * @param resultInfo 验证结果详细信息（输出）
     * @return AuthResult 验证结果
     */
    AuthResult verifyFingerprintOnly(AuthResultInfo& resultInfo);

    /**
     * @brief 删除用户
     * @param fingerprintId 指纹ID
     * @return true: 成功, false: 失败
     */
    bool deleteUser(uint8_t fingerprintId);

    /**
     * @brief 读取NFC卡信息
     * @param userInfo 用户信息（输出）
     * @return true: 成功, false: 失败
     */
    bool readNFCInfo(UserInfo& userInfo);

    /**
     * @brief 格式化NFC卡
     * @return true: 成功, false: 失败
     */
    bool formatNFCCard();

    /**
     * @brief 获取认证结果描述字符串
     * @param result 认证结果
     * @return 结果描述字符串
     */
    const char* authResultToString(AuthResult result);

    /**
     * @brief 获取注册结果描述字符串
     * @param result 注册结果
     * @return 结果描述字符串
     */
    const char* registerResultToString(RegisterResult result);

private:
    /**
     * @brief 发送命令到STM32
     * @param cmd 命令字符串
     */
    void sendCommand(const String& cmd);

    /**
     * @brief 等待STM32响应
     * @param timeout 超时时间（毫秒）
     * @return 响应字符串（空字符串表示超时）
     */
    String waitResponse(uint32_t timeout = RESPONSE_TIMEOUT);

    /**
     * @brief 解析响应字符串
     * @param response 响应字符串
     * @param prefix 期望的前缀
     * @return true: 匹配, false: 不匹配
     */
    bool parseResponse(const String& response, const String& prefix);

    /**
     * @brief 从十六进制字符串转换为整数
     * @param hexStr 十六进制字符串
     * @return 整数值
     */
    uint32_t hexToInt(const String& hexStr);

    /**
     * @brief 从整数转换为十六进制字符串
     * @param value 整数值
     * @param length 字符串长度（字节数）
     * @return 十六进制字符串
     */
    String intToHex(uint32_t value, uint8_t length);
};

#endif // __ESP32_USER_AUTH_H__
