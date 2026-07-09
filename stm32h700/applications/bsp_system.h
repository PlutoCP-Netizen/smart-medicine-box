/* filename: bsp_system.h */

#ifndef APPLICATIONS_BSP_SYSTEM_H_
#define APPLICATIONS_BSP_SYSTEM_H_

#include <rtthread.h>
#include <rtdevice.h>
#include "drv_common.h" // BSP提供的底层驱动头文件
#include "board.h"

// --- 包含所有应用模块的API头文件 ---
#include "app_led.h"
#include "app_key.h"
#include "app_motor.h"
#include "app_servo.h"
#include "app_uart_cmd.h"
#include "app_fingerprint.h"  /* AS608指纹模块 */
#include "app_max30102.h"     /* MAX30102心率血氧模块 */
#include "app_dht11.h"        /* DHT11温湿度传感器 */
#include "app_nfc.h"          /* NFC RFID读写器模块 */
#include "app_mq2.h"          /* MQ2气体传感器模块 */
// #include "app_esp32_comm.h"   /* ESP32-S3通信模块 - 已删除，使用app_esp32_send.c单向发送 */
#include "app_sensor_hub.h"   /* 传感器集成中心 */

// --- 全局变量声明 ---
// 任何包含了 bsp_system.h 的文件都能知道这些全局变量的存在
// 它们的实体定义在 main.c 中
extern rt_mq_t key_mq;
extern uint8_t ucled[LED_NUM];

#endif /* APPLICATIONS_BSP_SYSTEM_H_ */
