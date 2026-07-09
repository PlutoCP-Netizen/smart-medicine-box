/* filename: app_dht11.h */

#ifndef APPLICATIONS_APP_DHT11_H_
#define APPLICATIONS_APP_DHT11_H_

#include <rtthread.h>
#include <rtdevice.h>
#include "drv_common.h"

/**
 * @brief DHT11温湿度传感器驱动
 *
 * 硬件连接:
 *   - DATA引脚: PB0 (推挽输出 + 上拉，修改自PA4)
 *   - VCC: 3.3V 或 5V
 *   - GND: GND
 *
 * 特性:
 *   - 温度范围: 0~50°C (±2°C)
 *   - 湿度范围: 20%~90%RH (±5%RH)
 *   - 采样周期: ≥2秒
 *   - 通信协议: 单总线
 */

/* GPIO引脚定义 - 修改为PB0 */
#define DHT11_GPIO_PORT         GPIOB
#define DHT11_GPIO_PIN          GPIO_PIN_0
#define DHT11_GPIO_CLK_ENABLE() __HAL_RCC_GPIOB_CLK_ENABLE()

/* 快速GPIO操作宏 (寄存器直接访问，提高速度) */
#define DHT11_DQ_OUT_HIGH()     (DHT11_GPIO_PORT->BSRR = DHT11_GPIO_PIN)
#define DHT11_DQ_OUT_LOW()      (DHT11_GPIO_PORT->BSRR = (uint32_t)DHT11_GPIO_PIN << 16)
#define DHT11_DQ_IN()           ((DHT11_GPIO_PORT->IDR & DHT11_GPIO_PIN) != 0)

/* 错误码定义 */
#define DHT11_OK                0   // 读取成功
#define DHT11_ERR_TIMEOUT       1   // 超时错误
#define DHT11_ERR_CHECKSUM      2   // 校验和错误
#define DHT11_ERR_NO_RESPONSE   3   // 传感器无响应

/**
 * @brief 初始化DHT11传感器
 *
 * 配置GPIO为开漏输出模式，初始化DWT延时计数器
 *
 * @return 0-成功, 其他-失败
 */
void dht11_init(void);

/**
 * @brief 读取DHT11温湿度数据
 *
 * @param temp 温度值指针 (单位: °C)
 * @param humi 湿度值指针 (单位: %RH)
 * @return DHT11_OK-成功, 其他-错误码
 *
 * @note 两次读取间隔应≥2秒，否则可能读取失败
 */
uint8_t dht11_read_data(uint8_t *temp, uint8_t *humi);

/**
 * @brief 获取错误描述字符串
 *
 * @param err_code 错误码
 * @return 错误描述字符串
 */
const char* dht11_get_error_string(uint8_t err_code);

#endif /* APPLICATIONS_APP_DHT11_H_ */
