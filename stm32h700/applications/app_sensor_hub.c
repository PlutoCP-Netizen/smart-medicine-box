/* filename: app_sensor_hub.c */

#include "bsp_system.h"
#include "app_esp32_send.h"  /* 引入ESP32发送模块 */

static sensor_hub_data_t g_sensor_data = {0};
static rt_mutex_t sensor_mutex = RT_NULL;

/* 传感器数据更新线程 */
static void sensor_hub_thread_entry(void *parameter)
{
    rt_kprintf("[SensorHub] Thread started\n");

    while (1)
    {
        rt_mutex_take(sensor_mutex, RT_WAITING_FOREVER);

        /* 读取DHT11 */
        uint8_t temp, humi;
        if (dht11_read_data(&temp, &humi) == DHT11_OK)
        {
            g_sensor_data.temperature = (float)temp;
            g_sensor_data.humidity = (float)humi;
            g_sensor_data.dht11_valid = RT_TRUE;
        }
        else
        {
            g_sensor_data.dht11_valid = RT_FALSE;
        }

        /* 读取MQ2 */
        mq2_data_t mq2_data;
        if (mq2_read_data(&mq2_data) == RT_EOK)
        {
            g_sensor_data.mq2_raw = mq2_data.adc_value;
            g_sensor_data.mq2_voltage = (float)mq2_data.voltage_mv / 1000.0f;
            g_sensor_data.mq2_valid = RT_TRUE;
        }
        else
        {
            g_sensor_data.mq2_valid = RT_FALSE;
        }

        /* 读取MAX30102 */
        max30102_data_t max_data;
        if (max30102_get_data(&max_data) == RT_EOK && max_data.valid)
        {
            g_sensor_data.heart_rate = max_data.heart_rate;
            g_sensor_data.spo2 = max_data.spo2;
            g_sensor_data.max30102_valid = RT_TRUE;
        }
        else
        {
            g_sensor_data.max30102_valid = RT_FALSE;
        }

        g_sensor_data.last_update = rt_tick_get();

        rt_mutex_release(sensor_mutex);

        rt_thread_mdelay(1000); /* 每秒更新一次 */
    }
}

/* 获取传感器数据 */
rt_err_t sensor_hub_get_data(sensor_hub_data_t *data)
{
    if (data == RT_NULL)
        return -RT_EINVAL;

    rt_mutex_take(sensor_mutex, RT_WAITING_FOREVER);
    rt_memcpy(data, &g_sensor_data, sizeof(sensor_hub_data_t));
    rt_mutex_release(sensor_mutex);

    return RT_EOK;
}

/* 打印所有传感器数据 */
static int sensor_hub_show(int argc, char *argv[])
{
    sensor_hub_data_t data;
    sensor_hub_get_data(&data);

    rt_kprintf("\n========== Sensor Hub Data ==========\n");

    /* DHT11 */
    rt_kprintf("DHT11:\n");
    if (data.dht11_valid)
    {
        rt_kprintf("  Temperature: %.1f C\n", data.temperature);
        rt_kprintf("  Humidity:    %.1f %%\n", data.humidity);
    }
    else
    {
        rt_kprintf("  Status: ERROR\n");
    }

    /* MQ2 */
    rt_kprintf("\nMQ2:\n");
    if (data.mq2_valid)
    {
        rt_kprintf("  Raw Value: %u\n", data.mq2_raw);
        rt_kprintf("  Voltage:   %.3f V\n", data.mq2_voltage);
    }
    else
    {
        rt_kprintf("  Status: ERROR\n");
    }

    /* MAX30102 */
    rt_kprintf("\nMAX30102:\n");
    if (data.max30102_valid)
    {
        rt_kprintf("  Heart Rate: %d BPM\n", data.heart_rate);
        rt_kprintf("  SpO2:       %d %%\n", data.spo2);
    }
    else
    {
        rt_kprintf("  Status: ERROR\n");
    }

    rt_kprintf("\nLast Update: %u ms\n", data.last_update);
    rt_kprintf("=====================================\n\n");

    return 0;
}
MSH_CMD_EXPORT(sensor_hub_show, Show all sensor data);

/* 发送传感器数据到ESP32 */
static int sensor_hub_send(int argc, char *argv[])
{
    sensor_hub_data_t data;
    sensor_hub_get_data(&data);

    /* 使用send_data_to_esp32发送环境数据 */
    if (data.dht11_valid && data.mq2_valid)
    {
        send_data_to_esp32((uint8_t)data.temperature,
                          (uint8_t)data.humidity,
                          (uint16_t)data.mq2_raw);
        rt_kprintf("[SensorHub] Data sent to ESP32\n");
    }
    else
    {
        rt_kprintf("[SensorHub] Sensor data not valid\n");
    }

    return 0;
}
MSH_CMD_EXPORT(sensor_hub_send, Send sensor data to ESP32);

/* 自动发送模式 */
static rt_bool_t auto_send_enabled = RT_FALSE;

static void auto_send_thread_entry(void *parameter)
{
    rt_kprintf("[SensorHub] Auto-send thread started\n");

    while (1)
    {
        if (auto_send_enabled)
        {
            sensor_hub_send(0, RT_NULL);
        }
        rt_thread_mdelay(5000); /* 每5秒发送一次 */
    }
}

static int sensor_hub_auto(int argc, char *argv[])
{
    if (argc < 2)
    {
        rt_kprintf("Usage: sensor_hub_auto <on|off>\n");
        rt_kprintf("Current: %s\n", auto_send_enabled ? "ON" : "OFF");
        return 0;
    }

    if (rt_strcmp(argv[1], "on") == 0)
    {
        auto_send_enabled = RT_TRUE;
        rt_kprintf("[SensorHub] Auto-send enabled\n");
    }
    else if (rt_strcmp(argv[1], "off") == 0)
    {
        auto_send_enabled = RT_FALSE;
        rt_kprintf("[SensorHub] Auto-send disabled\n");
    }

    return 0;
}
MSH_CMD_EXPORT(sensor_hub_auto, Enable/disable auto-send mode);

/* 初始化传感器中心 */
static int sensor_hub_init(void)
{
    rt_thread_t tid;

    /* 创建互斥锁 */
    sensor_mutex = rt_mutex_create("sensor_mtx", RT_IPC_FLAG_FIFO);
    if (sensor_mutex == RT_NULL)
    {
        rt_kprintf("[SensorHub] Mutex creation failed\n");
        return -RT_ERROR;
    }

    /* 创建传感器更新线程 */
    tid = rt_thread_create("sensor_hub",
                           sensor_hub_thread_entry,
                           RT_NULL,
                           2048,
                           20,
                           20);
    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
    }
    else
    {
        rt_kprintf("[SensorHub] Thread creation failed\n");
        return -RT_ERROR;
    }

    /* 创建自动发送线程 */
    tid = rt_thread_create("auto_send",
                           auto_send_thread_entry,
                           RT_NULL,
                           1024,
                           25,
                           20);
    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
    }

    rt_kprintf("[SensorHub] Initialized successfully\n");
    return RT_EOK;
}
INIT_APP_EXPORT(sensor_hub_init);
