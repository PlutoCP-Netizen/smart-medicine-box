/* filename: app_esp32_send.c */
/* STM32发送传感器数据到ESP32 */

#include "bsp_system.h"

/* 全局UART5设备句柄 */
static rt_device_t g_uart5 = RT_NULL;

/**
 * @brief 发送传感器数据到ESP32
 *
 * 数据格式: DATA:temp=25,humi=60,gas=1200\n
 *
 * @param temp 温度值（°C）
 * @param humi 湿度值（%）
 * @param gas 气体浓度（ppm）
 */
void send_data_to_esp32(uint8_t temp, uint8_t humi, uint16_t gas)
{
    char buffer[64];
    rt_size_t len;

    /* 格式化数据字符串 */
    len = rt_sprintf(buffer, "DATA:temp=%d,humi=%d,gas=%d\n", temp, humi, gas);

    /* 通过UART5发送数据到ESP32 */
    if (g_uart5 != RT_NULL)
    {
        /* 发送数据 */
        rt_size_t written = rt_device_write(g_uart5, 0, buffer, len);

        /* 等待发送完成（简单延时，确保数据发出） */
        rt_thread_mdelay(10);

        /* 调试信息：确认UART5发送成功 */
        if (written == len)
        {
            rt_kprintf("[ESP32 Send] OK (%d bytes): %s", written, buffer);
        }
        else
        {
            rt_kprintf("[ESP32 Send] ERROR: wrote %d/%d bytes\n", written, len);
        }
    }
    else
    {
        /* UART5未找到 */
        rt_kprintf("[ESP32 Send] UART5 not initialized!\n");
    }
}

/**
 * @brief 发送K230检测结果到ESP32
 *
 * 数据格式: DETECT:cp\n
 *
 * @param name 检测到的目标名称
 */
void send_k230_detect_to_esp32(const char *name)
{
    char buffer[32];
    rt_size_t len;

    /* 格式化数据字符串 */
    len = rt_sprintf(buffer, "DETECT:%s\n", name);

    /* 通过UART5发送数据到ESP32 */
    if (g_uart5 != RT_NULL)
    {
        rt_size_t written = rt_device_write(g_uart5, 0, buffer, len);
        rt_thread_mdelay(10);

        if (written == len)
        {
            rt_kprintf("[ESP32 Send] K230 detect OK: %s", buffer);
        }
        else
        {
            rt_kprintf("[ESP32 Send] K230 detect ERROR: wrote %d/%d bytes\n", written, len);
        }
    }
    else
    {
        rt_kprintf("[ESP32 Send] UART5 not initialized!\n");
    }
}

/**
 * @brief 定时发送传感器数据到ESP32的线程
 */
static void esp32_send_thread_entry(void *parameter)
{
    uint8_t temperature, humidity;
    mq2_data_t mq2_data;
    uint8_t ret;

    rt_kprintf("[ESP32 Send] Thread started\n");

    /* 等待传感器初始化完成 */
    rt_thread_mdelay(3000);

    while (1)
    {
        /* 读取DHT11温湿度 */
        ret = dht11_read_data(&temperature, &humidity);

        /* 读取MQ2气体浓度 */
        mq2_read_data(&mq2_data);

        /* 发送数据到ESP32 */
        if (ret == DHT11_OK)
        {
            send_data_to_esp32(temperature, humidity, mq2_data.gas_ppm);
        }
        else
        {
            rt_kprintf("[ESP32 Send] DHT11 read failed: %s\n",
                       dht11_get_error_string(ret));
        }

        /* 每2秒发送一次 */
        rt_thread_mdelay(2000);
    }
}

/**
 * @brief 初始化ESP32发送线程
 */
int esp32_send_init(void)
{
    rt_thread_t tid;

    /* 查找并打开UART5设备 */
    g_uart5 = rt_device_find("uart5");
    if (g_uart5 == RT_NULL)
    {
        rt_kprintf("[ESP32 Send] ERROR: UART5 not found!\n");
        return -1;
    }

    /* 打开UART5设备（只打开一次） */
    if (rt_device_open(g_uart5, RT_DEVICE_FLAG_RDWR) != RT_EOK)
    {
        rt_kprintf("[ESP32 Send] ERROR: Failed to open UART5!\n");
        g_uart5 = RT_NULL;
        return -1;
    }

    rt_kprintf("[ESP32 Send] UART5 opened successfully\n");

    /* 创建线程 */
    tid = rt_thread_create("esp32_send",
                           esp32_send_thread_entry,
                           RT_NULL,
                           1024,
                           20,
                           10);

    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
        rt_kprintf("[ESP32 Send] Thread started\n");
        return 0;
    }

    /* 线程创建失败，关闭UART5 */
    rt_device_close(g_uart5);
    g_uart5 = RT_NULL;
    return -1;
}
INIT_APP_EXPORT(esp32_send_init);

/**
 * @brief 手动发送测试数据
 */
static int cmd_esp32_send(int argc, char *argv[])
{
    uint8_t temperature, humidity;
    mq2_data_t mq2_data;
    uint8_t ret;

    rt_kprintf("[ESP32 Send] Reading sensors...\n");

    /* 读取DHT11 */
    ret = dht11_read_data(&temperature, &humidity);
    if (ret != DHT11_OK)
    {
        rt_kprintf("[ESP32 Send] DHT11 read failed: %s\n",
                   dht11_get_error_string(ret));
        return -1;
    }

    /* 读取MQ2 */
    mq2_read_data(&mq2_data);

    /* 发送数据 */
    send_data_to_esp32(temperature, humidity, mq2_data.gas_ppm);

    rt_kprintf("[ESP32 Send] Data sent successfully\n");
    rt_kprintf("  Temperature: %d C\n", temperature);
    rt_kprintf("  Humidity: %d %%\n", humidity);
    rt_kprintf("  Gas: %d ppm\n", mq2_data.gas_ppm);

    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_esp32_send, esp32_send, Send sensor data to ESP32);
