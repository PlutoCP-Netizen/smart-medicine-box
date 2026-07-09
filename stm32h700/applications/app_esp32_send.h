/* filename: app_esp32_send.h */
/* STM32发送传感器数据到ESP32 - 头文件 */

#ifndef APPLICATIONS_APP_ESP32_SEND_H_
#define APPLICATIONS_APP_ESP32_SEND_H_

#include <rtthread.h>

/**
 * @brief 发送传感器数据到ESP32
 *
 * @param temp 温度值（°C）
 * @param humi 湿度值（%）
 * @param gas 气体浓度（ppm）
 */
void send_data_to_esp32(uint8_t temp, uint8_t humi, uint16_t gas);

/**
 * @brief 初始化ESP32发送线程
 * @return 0-成功, -1-失败
 */
int esp32_send_init(void);

#endif /* APPLICATIONS_APP_ESP32_SEND_H_ */
