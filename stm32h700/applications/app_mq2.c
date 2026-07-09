/* filename: app_mq2.c */
/* MQ2烟雾气体传感器驱动 - 智能药箱项目 */

#include "bsp_system.h"

/* ADC设备句柄 */
static rt_adc_device_t mq2_adc_dev = RT_NULL;

/* 语音播报 - 使用UART6 */
static rt_device_t asr_uart = RT_NULL;
static rt_tick_t last_gas_alert = 0;
static mq2_level_t last_alert_level = MQ2_LEVEL_SAFE;
#define MQ2_ALERT_INTERVAL_MS       10000
static rt_thread_t mq2_monitor_thread = RT_NULL;

/* 函数前置声明 */
static void mq2_monitor_thread_entry(void *parameter);

/**
 * @brief 初始化MQ2传感器
 */
int mq2_init(void)
{
    mq2_adc_dev = (rt_adc_device_t)rt_device_find(MQ2_ADC_DEV_NAME);
    if (mq2_adc_dev == RT_NULL)
    {
        rt_kprintf("[MQ2] Init failed\n");
        return -RT_ERROR;
    }

    rt_adc_enable(mq2_adc_dev, MQ2_ADC_CHANNEL);
    rt_kprintf("[MQ2] OK (PA4)\n");

    /* 打开UART6用于语音播报 */
    asr_uart = rt_device_find("uart6");
    if (asr_uart != RT_NULL)
    {
        rt_device_open(asr_uart, RT_DEVICE_FLAG_RDWR);
        rt_kprintf("[MQ2] ASR UART6 opened\n");
    }

    /* 创建监控线程 */
    mq2_monitor_thread = rt_thread_create("mq2_mon",
                                          mq2_monitor_thread_entry,
                                          RT_NULL,
                                          1024,
                                          18,
                                          20);

    if (mq2_monitor_thread != RT_NULL)
    {
        rt_thread_startup(mq2_monitor_thread);
        rt_kprintf("[MQ2] Monitor thread started\n");
    }

    return RT_EOK;
}
INIT_APP_EXPORT(mq2_init);

/**
 * @brief 读取MQ2气体浓度
 *
 * 换算说明：
 * 1. ADC读取值 → STM32测量电压 (0-3.3V)
 * 2. STM32测量电压 → MQ2实际输出电压 (0-5V，需要除以分压比)
 * 3. MQ2实际输出电压 → 气体浓度 (ppm)
 */
rt_err_t mq2_read_data(mq2_data_t *data)
{
    rt_uint32_t actual_voltage_mv;  /* MQ2实际输出电压 */

    if (mq2_adc_dev == RT_NULL || data == RT_NULL)
        return -RT_ERROR;

    /* 读取ADC原始值 (0-4095) */
    data->adc_value = rt_adc_read(mq2_adc_dev, MQ2_ADC_CHANNEL);

    /* 计算STM32测量到的电压 (0-3.3V) */
    data->voltage_mv = (data->adc_value * MQ2_VREF_MV) / 4095;

#if MQ2_USE_DIVIDER
    /* 使用分压电路：还原MQ2实际输出电压 (0-5V) */
    /* actual_voltage = measured_voltage / divider_ratio */
    actual_voltage_mv = (rt_uint32_t)((float)data->voltage_mv / MQ2_DIVIDER_RATIO);

    /* 限制最大值为5V */
    if (actual_voltage_mv > MQ2_MAX_VOLTAGE_MV)
        actual_voltage_mv = MQ2_MAX_VOLTAGE_MV;
#else
    /* 直接连接（危险！）：测量电压就是实际电压 */
    actual_voltage_mv = data->voltage_mv;
#endif

    /* 计算气体浓度 (ppm)
     * 简化换算：假设线性关系，5V对应1000ppm
     * 实际应用中需要根据MQ2数据手册的特性曲线进行校准
     */
    data->gas_ppm = (actual_voltage_mv * 1000) / MQ2_MAX_VOLTAGE_MV;

    /* 判断浓度等级 */
    if (data->gas_ppm < MQ2_THRESHOLD_LOW)
        data->level = MQ2_LEVEL_SAFE;
    else if (data->gas_ppm < MQ2_THRESHOLD_MID)
        data->level = MQ2_LEVEL_LOW;
    else if (data->gas_ppm < MQ2_THRESHOLD_HIGH)
        data->level = MQ2_LEVEL_MID;
    else if (data->gas_ppm < 800)
        data->level = MQ2_LEVEL_HIGH;
    else
        data->level = MQ2_LEVEL_DANGER;

    return RT_EOK;
}

/**
 * @brief 获取浓度等级描述
 */
const char* mq2_get_level_string(mq2_level_t level)
{
    const char* levels[] = {"Safe", "Low", "Medium", "High", "Danger"};
    return (level <= MQ2_LEVEL_DANGER) ? levels[level] : "Unknown";
}

static void mq2_check_and_alert(mq2_data_t *data)
{
    rt_tick_t current_tick = rt_tick_get();

    if (data->level == MQ2_LEVEL_SAFE || asr_uart == RT_NULL)
    {
        last_alert_level = MQ2_LEVEL_SAFE;
        return;
    }

    rt_bool_t should_alert = RT_FALSE;

    if (data->level != last_alert_level)
    {
        should_alert = RT_TRUE;
    }
    else if ((current_tick - last_gas_alert) > rt_tick_from_millisecond(MQ2_ALERT_INTERVAL_MS))
    {
        should_alert = RT_TRUE;
    }

    if (should_alert)
    {
        switch (data->level)
        {
            case MQ2_LEVEL_LOW:
                rt_device_write(asr_uart, 0, "density", 7);
                break;
            case MQ2_LEVEL_MID:
                rt_device_write(asr_uart, 0, "density", 7);
                break;
            case MQ2_LEVEL_HIGH:
                rt_device_write(asr_uart, 0, "density", 7);
                break;
            case MQ2_LEVEL_DANGER:
                rt_device_write(asr_uart, 0, "density", 7);
                break;
            default:
                break;
        }

        last_gas_alert = current_tick;
        last_alert_level = data->level;
    }
}

/**
 * @brief MQ2监控线程入口
 */
static void mq2_monitor_thread_entry(void *parameter)
{
    mq2_data_t data;

    rt_kprintf("[MQ2] Monitor thread started\n");

    /* 等待传感器预热 */
    rt_thread_mdelay(2000);

    while (1)
    {
        /* 读取气体浓度 */
        if (mq2_read_data(&data) == RT_EOK)
        {
            /* 检测异常并语音播报 */
            mq2_check_and_alert(&data);
        }

        /* 每2秒检测一次 */
        rt_thread_mdelay(2000);
    }
}

/**
 * @brief 读取气体浓度命令
 */
static int cmd_mq2_read(int argc, char **argv)
{
    mq2_data_t data;
    rt_uint32_t actual_voltage_mv;

    (void)argc;
    (void)argv;

    if (mq2_read_data(&data) != RT_EOK)
    {
        rt_kprintf("[MQ2] Read failed\n");
        return -1;
    }

    /* 计算MQ2实际输出电压（用于显示） */
#if MQ2_USE_DIVIDER
    actual_voltage_mv = (rt_uint32_t)((float)data.voltage_mv / MQ2_DIVIDER_RATIO);
#else
    actual_voltage_mv = data.voltage_mv;
#endif

    rt_kprintf("[MQ2] ADC=%d STM32_V=%dmV MQ2_V=%dmV Gas=%dppm Lv=%s\n",
              data.adc_value, data.voltage_mv, actual_voltage_mv, data.gas_ppm,
              mq2_get_level_string(data.level));

#if MQ2_USE_DIVIDER
    rt_kprintf("[MQ2] Using voltage divider (ratio=0.667)\n");
#else
    rt_kprintf("[MQ2] WARNING: Direct connection! Risk of damaging STM32!\n");
#endif

    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_mq2_read, mq2, Read MQ2 gas sensor);

