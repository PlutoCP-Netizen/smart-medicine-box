/* filename: app_uart_cmd.c */
/* 串口命令接收模块 - 智能药箱项目 */

#include "app_uart_cmd.h"
#include "app_servo.h"
#include "user_auth_simple.h"
#include <rtthread.h>
#include <rtdevice.h>
#include <string.h>

/* 接收缓冲区大小 */
#define RX_BUFFER_SIZE  32

/* 模块私有变量 */
static rt_device_t uart_dev = RT_NULL;
static rt_sem_t rx_sem = RT_NULL;
static char rx_buffer[RX_BUFFER_SIZE];
static rt_uint8_t rx_index = 0;

/**
 * @brief 串口接收回调函数
 */
static rt_err_t uart_rx_callback(rt_device_t dev, rt_size_t size)
{
    /* 释放信号量通知接收线程 */
    rt_sem_release(rx_sem);
    return RT_EOK;
}

/**
 * @brief 处理接收到的命令
 * @param cmd 命令字符串
 */
static void process_command(const char *cmd)
{
    rt_kprintf("[UART CMD] Received: %s\n", cmd);

    /* 检查是否是人脸识别命令（格式：FACE:cp） */
    if (strncmp(cmd, "FACE:", 5) == 0)
    {
        const char *face_name = cmd + 5;  /* 跳过 "FACE:" */
        rt_kprintf("[UART CMD] -> Face recognition: %s\n", face_name);

        rt_uint8_t user_id;
        auth_result_t result = simple_face_verify(face_name, &user_id);

        if (result == AUTH_OK)
        {
            rt_kprintf("[UART CMD] -> Authentication successful! User ID: %d\n", user_id);
        }
        else
        {
            rt_kprintf("[UART CMD] -> Authentication failed!\n");
        }
        return;
    }

    if (strcmp(cmd, "open1") == 0)
    {
        /* 收到open1命令，舵机转到90度 */
        rt_kprintf("[UART CMD] -> Servo to 90 degrees\n");
        servo_set_angle(SERVO_ANGLE_OPEN);
    }
    else if (strcmp(cmd, "close1") == 0)
    {
        /* 收到close1命令，舵机回到0度 */
        rt_kprintf("[UART CMD] -> Servo to 0 degrees\n");
        servo_set_angle(SERVO_ANGLE_CLOSE);
    }
    else
    {
        rt_kprintf("[UART CMD] Unknown command: %s\n", cmd);
    }
}

/**
 * @brief 串口接收线程入口
 */
static void uart_rx_thread_entry(void *parameter)
{
    char ch;

    rt_kprintf("[UART CMD] RX thread started, waiting for commands...\n");

    while (1)
    {
        /* 等待信号量 */
        rt_sem_take(rx_sem, RT_WAITING_FOREVER);

        /* 读取所有可用数据 */
        while (rt_device_read(uart_dev, -1, &ch, 1) == 1)
        {
            /* 检测换行符或回车符作为命令结束 */
            if (ch == '\n' || ch == '\r')
            {
                if (rx_index > 0)
                {
                    rx_buffer[rx_index] = '\0';  /* 添加字符串结束符 */
                    process_command(rx_buffer);
                    rx_index = 0;  /* 重置缓冲区索引 */
                }
            }
            else
            {
                /* 存储字符到缓冲区 */
                if (rx_index < RX_BUFFER_SIZE - 1)
                {
                    rx_buffer[rx_index++] = ch;
                }
                else
                {
                    /* 缓冲区溢出，重置 */
                    rx_index = 0;
                    rt_kprintf("[UART CMD] Buffer overflow, reset\n");
                }
            }
        }
    }
}

/**
 * @brief 串口命令模块初始化
 * @return 0成功, -1失败
 */
int uart_cmd_init(void)
{
    rt_thread_t tid;

    /* 查找串口设备 */
    uart_dev = rt_device_find(UART_CMD_DEV_NAME);
    if (uart_dev == RT_NULL)
    {
        rt_kprintf("[UART CMD] Device '%s' not found!\n", UART_CMD_DEV_NAME);
        return -1;
    }

    /* 创建信号量 */
    rx_sem = rt_sem_create("uart_rx", 0, RT_IPC_FLAG_FIFO);
    if (rx_sem == RT_NULL)
    {
        rt_kprintf("[UART CMD] Semaphore creation failed!\n");
        return -1;
    }

    /* 以中断接收模式打开串口 */
    rt_device_open(uart_dev, RT_DEVICE_FLAG_INT_RX);

    /* 设置接收回调 */
    rt_device_set_rx_indicate(uart_dev, uart_rx_callback);

    /* 创建接收线程 */
    tid = rt_thread_create("uart_rx",
                           uart_rx_thread_entry,
                           RT_NULL,
                           1024,    /* 堆栈大小 */
                           16,      /* 优先级 */
                           20);     /* 时间片 */

    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
        rt_kprintf("[UART CMD] Initialized on %s\n", UART_CMD_DEV_NAME);
        return 0;
    }
    else
    {
        rt_kprintf("[UART CMD] Thread creation failed!\n");
        return -1;
    }
}
