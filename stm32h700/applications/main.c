/* filename: main.c */

#include "bsp_system.h" // 关键：包含这个总头文件，而不是drv_gpio.h等

/*
 * --- 全局变量定义 ---
 * 这些变量在其他模块的 .h 文件中被声明为 extern,
 * 我们需要在 main.c 这个中心文件里为它们分配实际的内存空间。
 */
rt_mq_t key_mq = RT_NULL;
uint8_t ucled[LED_NUM] = {0}; // ucled[0]=R, ucled[1]=G, ucled[2]=B

/* --- 状态机定义 --- */
typedef enum
{
    STATE_STOP,
    STATE_FORWARD_LOW,
    STATE_FORWARD_HIGH,
    STATE_REVERSE_MID
} motor_state_t;

// 当前状态
static motor_state_t current_state = STATE_STOP;

/* DHT11后台线程已移除 - 改为使用MSH命令触发读取 */

/**
 * @brief 主逻辑处理线程
 *
 * 这个线程等待按键消息，然后根据消息更新状态机，
 * 并调用电机和LED模块的API来执行相应动作。
 */
void main_logic_thread_entry(void *parameter)
{
    rt_uint8_t key_val;
    rt_kprintf("\n[Main Logic] Thread started, waiting for key event...\n");

    // 初始状态：电机失能，LED熄灭
    motor_disable();
    motor_stop();
    ucled[0] = 0; ucled[1] = 0; ucled[2] = 0;

    while (1)
    {
        // 从消息队列接收按键消息，永久等待
        if (rt_mq_recv(key_mq, &key_val, 1, RT_WAITING_FOREVER) == RT_EOK)
        {
            // 检查是否是我们关心的按键
            if (key_val == KEY0_PRESS)
            {
                // 循环切换状态 (0 -> 1 -> 2 -> 3 -> 0)
                current_state = (motor_state_t)(((int)current_state + 1) % 4);

                rt_kprintf("\n[Main Logic] Key0 Press! New state: %d\n", current_state);

                switch (current_state)
                {
                    case STATE_STOP:
                        rt_kprintf(">> Action: Stop motor, turn off LED.\n");
                        motor_stop();    // 停止PWM脉冲
                        motor_disable(); // 失能驱动器以省电
                        ucled[0] = 0; ucled[1] = 0; ucled[2] = 0; // 关闭所有LED
                        break;

                    case STATE_FORWARD_LOW:
                        rt_kprintf(">> Action: Forward low speed (400pps), LED Red.\n");
                        motor_enable();       // 使能驱动器
                        motor_set_direction(MOTOR_DIR_FORWARD);
                        motor_set_speed(400); // 设置400pps速度
                        ucled[0] = 1; ucled[1] = 0; ucled[2] = 0; // 亮红灯
                        break;

                    case STATE_FORWARD_HIGH:
                        rt_kprintf(">> Action: Forward high speed (1600pps), LED Green.\n");
                        motor_enable();        // 使能驱动器
                        motor_set_direction(MOTOR_DIR_FORWARD);
                        motor_set_speed(1600); // 设置1600pps速度
                        ucled[0] = 0; ucled[1] = 1; ucled[2] = 0; // 亮绿灯
                        break;

                    case STATE_REVERSE_MID:
                        rt_kprintf(">> Action: Reverse mid speed (800pps), LED Blue.\n");
                        motor_enable();       // 使能驱动器
                        motor_set_direction(MOTOR_DIR_REVERSE);
                        motor_set_speed(800); // 设置800pps速度
                        ucled[0] = 0; ucled[1] = 0; ucled[2] = 1; // 亮蓝灯
                        break;
                }
            }
        }
    }
}


int main(void)
{
    rt_thread_t tid = RT_NULL;
    extern uint32_t SystemCoreClock;

    /* 系统时钟验证 (关键修复) */
    rt_kprintf("\n========================================\n");
    rt_kprintf("System Clock Verification\n");
    rt_kprintf("========================================\n");
    rt_kprintf("SystemCoreClock    : %lu Hz (%lu MHz)\n",
               SystemCoreClock, SystemCoreClock / 1000000);
    rt_kprintf("BSP_CLOCK_SYSTEM   : %d MHz\n", BSP_CLOCK_SYSTEM_FREQ_MHZ);
    rt_kprintf("Expected           : 120 MHz\n");

    if (SystemCoreClock != 120000000) {
        rt_kprintf("WARNING: SystemCoreClock mismatch!\n");
    } else if (BSP_CLOCK_SYSTEM_FREQ_MHZ != 120) {
        rt_kprintf("WARNING: BSP_CLOCK_SYSTEM_FREQ_MHZ mismatch!\n");
    } else {
        rt_kprintf("Status             : OK\n");
    }
    rt_kprintf("========================================\n\n");

    /* 1. 创建消息队列，用于按键线程和主逻辑线程通信 */
    key_mq = rt_mq_create("key_mq", 1, 16, RT_IPC_FLAG_FIFO);
    if (key_mq == RT_NULL)
    {
        rt_kprintf("[Main ERR] Message queue creation failed!\n");
        return -1;
    }
    rt_kprintf("[Main] Message queue 'key_mq' created.\n");

    /*
     * 2. 初始化各个硬件模块线程
     *    - Led_Init() 会创建并启动一个线程，用于刷新LED状态
     *    - Key_Hw_Init() 会创建并启动一个线程，用于扫描按键并发送消息
     *    - motor_init() 是通过 INIT_APP_EXPORT 自动初始化的，无需手动调用
     *    - esp32_send_init() 通过 INIT_APP_EXPORT 自动初始化（单向发送数据到ESP32）
     *    - fingerprint_init() 通过 INIT_APP_EXPORT 自动初始化
     *    - max30102_init() 通过 INIT_APP_EXPORT 自动初始化
     */
    Led_Init();
    Key_Hw_Init();
    servo_init();       /* 初始化舵机 */
    uart_cmd_init();    /* 初始化串口命令接收 */
    dht11_init();       /* 初始化DHT11温湿度传感器 */
    rt_kprintf("[Main] LED, Key, Servo, UART CMD, DHT11 initialized.\n");
    rt_kprintf("[Main] ESP32, Fingerprint, MAX30102 auto-initialized via INIT_APP_EXPORT.\n");


    /* 3. 创建主逻辑处理线程 */
    tid = rt_thread_create("main_logic",
                           main_logic_thread_entry,
                           RT_NULL,
                           1024, // 堆栈大小
                           15,   // 优先级 (比驱动线程高)
                           20);  // 时间片

    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
    }
    else
    {
        rt_kprintf("[Main ERR] Main logic thread creation failed!\n");
        return -1;
    }

    /* DHT11后台线程已移除 - 使用 'dht11' 命令手动读取 */
    rt_kprintf("[Main] DHT11 ready. Use 'dht11' command to read sensor.\n");

    return 0; // main函数在RTOS中完成初始化后即可返回
}
