/* filename: app_led.c */

#include "bsp_system.h"

/* --- 用户配置：定义RGB LED引脚 --- */
#define LED0_PIN   GET_PIN(C, 0) // 假设为 Red 通道
#define LED1_PIN   GET_PIN(C, 1) // 假设为 Green 通道
#define LED2_PIN   GET_PIN(C, 2) // 假设为 Blue 通道

static void led_thread_entry(void *parameter)
{
    // 初始化引脚模式
    rt_pin_mode(LED0_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(LED1_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(LED2_PIN, PIN_MODE_OUTPUT);

    rt_kprintf("[LED] Thread started, refreshing pins PC0, PC1, PC2...\n");

    while (1)
    {
        // ucled 数组由 main_logic_thread 控制，本线程只负责根据数组状态刷新LED
        // 假设低电平点亮
        rt_pin_write(LED0_PIN, ucled[0] ? PIN_LOW : PIN_HIGH);
        rt_pin_write(LED1_PIN, ucled[1] ? PIN_LOW : PIN_HIGH);
        rt_pin_write(LED2_PIN, ucled[2] ? PIN_LOW : PIN_HIGH);

        rt_thread_mdelay(50); // 每50ms刷新一次LED状态
    }
}

void Led_Init(void)
{
    rt_thread_t tid = rt_thread_create("led_thread", led_thread_entry, RT_NULL, 512, 25, 10);
    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
    }
    else
    {
        rt_kprintf("[LED ERR] Thread creation failed!\n");
    }
}
