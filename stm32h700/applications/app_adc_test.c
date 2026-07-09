/* filename: app_adc_test.c */
/* ADC功能测试程序 - 用于验证STM32H7的ADC是否正常工作 */

#include "bsp_system.h"

/**
 * @brief 测试ADC寄存器状态
 */
static int cmd_adc_reg(int argc, char **argv)
{
    rt_adc_device_t adc_dev;
    ADC_HandleTypeDef *hadc;
    rt_uint32_t channel;

    if (argc != 2)
    {
        rt_kprintf("Usage: adc_reg <channel>\n");
        rt_kprintf("Example: adc_reg 18\n");
        return -1;
    }

    channel = atoi(argv[1]);

    /* 获取ADC设备 */
    adc_dev = (rt_adc_device_t)rt_device_find("adc1");
    if (adc_dev == RT_NULL)
    {
        rt_kprintf("[ADC] ADC1 device not found!\n");
        return -1;
    }

    /* 获取HAL句柄 */
    hadc = (ADC_HandleTypeDef *)adc_dev->parent.user_data;

    rt_kprintf("\n========== Before Reading Channel %d ==========\n", channel);
    rt_kprintf("ADC1->CR    : 0x%08X\n", hadc->Instance->CR);
    rt_kprintf("ADC1->CFGR  : 0x%08X\n", hadc->Instance->CFGR);
    rt_kprintf("ADC1->PCSEL : 0x%08X (Channel Preselection)\n", hadc->Instance->PCSEL);
    rt_kprintf("ADC1->SQR1  : 0x%08X (Sequence Register)\n", hadc->Instance->SQR1);
    rt_kprintf("ADC1->SMPR1 : 0x%08X (Sample Time 1)\n", hadc->Instance->SMPR1);
    rt_kprintf("ADC1->SMPR2 : 0x%08X (Sample Time 2)\n", hadc->Instance->SMPR2);

    /* 使能并读取ADC */
    rt_adc_enable(adc_dev, channel);
    rt_uint32_t adc_value = rt_adc_read(adc_dev, channel);

    rt_kprintf("\n========== After Reading Channel %d ==========\n", channel);
    rt_kprintf("ADC1->CR    : 0x%08X\n", hadc->Instance->CR);
    rt_kprintf("ADC1->CFGR  : 0x%08X\n", hadc->Instance->CFGR);
    rt_kprintf("ADC1->PCSEL : 0x%08X (Channel Preselection)\n", hadc->Instance->PCSEL);
    rt_kprintf("ADC1->SQR1  : 0x%08X (Sequence Register)\n", hadc->Instance->SQR1);
    rt_kprintf("ADC1->SMPR1 : 0x%08X (Sample Time 1)\n", hadc->Instance->SMPR1);
    rt_kprintf("ADC1->SMPR2 : 0x%08X (Sample Time 2)\n", hadc->Instance->SMPR2);
    rt_kprintf("ADC1->DR    : 0x%08X (Data Register)\n", hadc->Instance->DR);
    rt_kprintf("ADC1->ISR   : 0x%08X (Status Register)\n", hadc->Instance->ISR);

    rt_kprintf("\nADC Value: %d, Voltage: %dmV\n", adc_value, (adc_value * 3300) / 4095);
    rt_kprintf("================================================\n\n");

    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_adc_reg, adc_reg, Show ADC registers);

/**
 * @brief 测试ADC内部参考电压通道
 *
 * STM32H7的ADC3有内部参考电压通道(VREFINT)
 * 典型值：1.21V (在25°C时)
 * 可以用来验证ADC是否正常工作
 */
static int cmd_adc_test_vrefint(int argc, char **argv)
{
    rt_adc_device_t adc_dev;
    rt_uint32_t adc_value;
    rt_uint32_t voltage_mv;

    (void)argc;
    (void)argv;

    /* 打开ADC1设备 */
    adc_dev = (rt_adc_device_t)rt_device_find("adc1");
    if (adc_dev == RT_NULL)
    {
        rt_kprintf("[ADC Test] ADC1 device not found!\n");
        return -1;
    }

    rt_kprintf("\n[ADC Test] Testing ADC1 functionality...\n");
    rt_kprintf("=========================================\n");

    /* 测试通道0-19 */
    for (int ch = 0; ch <= 19; ch++)
    {
        /* 使能ADC通道 */
        rt_adc_enable(adc_dev, ch);

        /* 读取ADC值 */
        adc_value = rt_adc_read(adc_dev, ch);

        /* 计算电压值 (假设参考电压3.3V, 12位ADC) */
        voltage_mv = (adc_value * 3300) / 4095;

        rt_kprintf("  CH%02d: ADC=%4d, Voltage=%4dmV\n", ch, adc_value, voltage_mv);

        /* 禁用ADC通道 */
        rt_adc_disable(adc_dev, ch);

        /* 延时避免过快采样 */
        rt_thread_mdelay(10);
    }

    rt_kprintf("=========================================\n");
    rt_kprintf("[ADC Test] Test completed!\n\n");

    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_adc_test_vrefint, adc_test, Test ADC channels 0-19);

/**
 * @brief 测试指定ADC通道
 */
static int cmd_adc_read(int argc, char **argv)
{
    rt_adc_device_t adc_dev;
    rt_uint32_t channel;
    rt_uint32_t adc_value;
    rt_uint32_t voltage_mv;

    if (argc != 2)
    {
        rt_kprintf("Usage: adc_read <channel>\n");
        rt_kprintf("Example: adc_read 18\n");
        return -1;
    }

    channel = atoi(argv[1]);

    /* 打开ADC1设备 */
    adc_dev = (rt_adc_device_t)rt_device_find("adc1");
    if (adc_dev == RT_NULL)
    {
        rt_kprintf("[ADC] ADC1 device not found!\n");
        return -1;
    }

    /* 使能ADC通道 */
    rt_adc_enable(adc_dev, channel);

    /* 连续读取10次取平均值 */
    rt_uint32_t sum = 0;
    for (int i = 0; i < 10; i++)
    {
        adc_value = rt_adc_read(adc_dev, channel);
        sum += adc_value;
        rt_thread_mdelay(10);
    }
    adc_value = sum / 10;

    /* 计算电压值 */
    voltage_mv = (adc_value * 3300) / 4095;

    rt_kprintf("[ADC] Channel %d: ADC=%d, Voltage=%dmV (Average of 10 samples)\n",
               channel, adc_value, voltage_mv);

    /* 禁用ADC通道 */
    rt_adc_disable(adc_dev, channel);

    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_adc_read, adc_read, Read ADC channel value);
