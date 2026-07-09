/* filename: app_key.c */

#include "bsp_system.h" // 包含总头文件

// 定义按键引脚，假设为PC13
#define KEY0_PIN    GET_PIN(C, 13)

static void key_thread_entry(void *parameter)
{
    rt_uint8_t key_val;

    rt_pin_mode(KEY0_PIN, PIN_MODE_INPUT_PULLUP);
    rt_kprintf("[Key] Thread started, scanning pin PC13...\n");

    while (1)
    {
        if (rt_pin_read(KEY0_PIN) == PIN_LOW)
        {
            rt_thread_mdelay(20); // 延时消抖
            if (rt_pin_read(KEY0_PIN) == PIN_LOW)
            {
                key_val = KEY0_PRESS;
                rt_kprintf("[Key] Pressed! Sending message: %d\n", key_val);

                // 发送消息到消息队列
                rt_err_t send_result = rt_mq_send(key_mq, &key_val, 1);
                if (send_result != RT_EOK)
                {
                    rt_kprintf("[Key ERR] Message send failed! Code: %d\n", send_result);
                }

                while(rt_pin_read(KEY0_PIN) == PIN_LOW); // 等待按键释放
                rt_kprintf("[Key] Released!\n");
            }
        }
        rt_thread_mdelay(50); // 每50ms扫描一次，降低CPU占用
    }
}

int Key_Hw_Init(void)
{
    rt_thread_t tid;

    tid = rt_thread_create("key_thread",
                            key_thread_entry,
                            RT_NULL,
                            512,  // 堆栈大小
                            20,   // 优先级
                            10);  // 时间片

    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
        return 0;
    }

    rt_kprintf("[Key ERR] Thread creation failed!\n");
    return -1;
}

