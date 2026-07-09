/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2018-12-13     zylx         first version
 * 2021-01-28     Vincent      Support H7 series
 */

#include <board.h>

#ifdef RT_USING_PWM
#include "drv_config.h"
#include <rtdevice.h>

#define DBG_TAG "drv.pwm"
#define DBG_LVL DBG_INFO
#include <rtdbg.h>

/* 外部函数声明 */
extern void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

enum
{
#ifdef BSP_USING_PWM1
    PWM1_INDEX,
#endif
#ifdef BSP_USING_PWM2
    PWM2_INDEX,
#endif
#ifdef BSP_USING_PWM3
    PWM3_INDEX,
#endif
#ifdef BSP_USING_PWM4
    PWM4_INDEX,
#endif
#ifdef BSP_USING_PWM5
    PWM5_INDEX,
#endif
#ifdef BSP_USING_PWM8
    PWM8_INDEX,
#endif
#ifdef BSP_USING_PWM12
    PWM12_INDEX,
#endif
#ifdef BSP_USING_PWM15
    PWM15_INDEX,
#endif
#ifdef BSP_USING_PWM16
    PWM16_INDEX,
#endif
#ifdef BSP_USING_PWM17
    PWM17_INDEX,
#endif
};

struct stm32_pwm
{
    struct rt_device_pwm pwm_device;
    TIM_HandleTypeDef    tim_handle;
    char                 *name;
};

static struct stm32_pwm stm32_pwm_obj[] =
{
#ifdef BSP_USING_PWM1
    {
        .name = "pwm1",
        .tim_handle.Instance = TIM1,
    },
#endif
#ifdef BSP_USING_PWM2
    {
        .name = "pwm2",
        .tim_handle.Instance = TIM2,
    },
#endif
#ifdef BSP_USING_PWM3
    {
        .name = "pwm3",
        .tim_handle.Instance = TIM3,
    },
#endif
#ifdef BSP_USING_PWM4
    {
        .name = "pwm4",
        .tim_handle.Instance = TIM4,
    },
#endif
#ifdef BSP_USING_PWM5
    {
        .name = "pwm5",
        .tim_handle.Instance = TIM5,
    },
#endif
#ifdef BSP_USING_PWM8
    {
        .name = "pwm8",
        .tim_handle.Instance = TIM8,
    },
#endif
#ifdef BSP_USING_PWM12
    {
        .name = "pwm12",
        .tim_handle.Instance = TIM12,
    },
#endif
#ifdef BSP_USING_PWM15
    {
        .name = "pwm15",
        .tim_handle.Instance = TIM15,
    },
#endif
#ifdef BSP_USING_PWM16
    {
        .name = "pwm16",
        .tim_handle.Instance = TIM16,
    },
#endif
#ifdef BSP_USING_PWM17
    {
        .name = "pwm17",
        .tim_handle.Instance = TIM17,
    },
#endif
};

/* 获取H7系列定时器时钟频率的专用函数 */
static rt_uint32_t get_tim_clk_freq(TIM_TypeDef *timx)
{
    RCC_ClkInitTypeDef clkconfig;
    rt_uint32_t pclk1, pclk2;
    rt_uint32_t tim_clk_freq = 0;
    uint32_t latency;

    HAL_RCC_GetClockConfig(&clkconfig, &latency);
    pclk1 = HAL_RCC_GetPCLK1Freq();
    pclk2 = HAL_RCC_GetPCLK2Freq();

#if defined(SOC_SERIES_STM32H7)
    /* H7系列的定时器时钟源频率计算规则: APB预分频器不为1时, 定时器时钟 = APB时钟 x 2 */
    if (clkconfig.APB1CLKDivider != RCC_HCLK_DIV1)
    {
        pclk1 *= 2;
    }
    if (clkconfig.APB2CLKDivider != RCC_HCLK_DIV1)
    {
        pclk2 *= 2;
    }
#endif

    /* 根据定时器挂载在哪个APB总线上来决定其时钟源 */
    /* 注意: TIM1和TIM8在H7上挂载于APB2 */
    if (timx == TIM1 || timx == TIM8)
    {
        tim_clk_freq = pclk2;
    }
    else // 其他通用定时器等挂载于APB1
    {
        tim_clk_freq = pclk1;
    }

    return tim_clk_freq;
}

static rt_err_t drv_pwm_control(struct rt_device_pwm *device, int cmd, void *arg);

static struct rt_pwm_ops drv_ops =
{
    drv_pwm_control
};

static rt_err_t drv_pwm_enable(TIM_HandleTypeDef *htim, struct rt_pwm_configuration *configuration, rt_bool_t enable)
{
    rt_uint32_t hal_channel = 0x04 * (configuration->channel - 1);
    if (!enable)
    {
        HAL_TIM_PWM_Stop(htim, hal_channel);
    }
    else
    {
        HAL_TIM_PWM_Start(htim, hal_channel);

        /* 高级定时器(TIM1/TIM8)需要使能主输出(MOE位) */
        if (htim->Instance == TIM1 || htim->Instance == TIM8)
        {
            __HAL_TIM_MOE_ENABLE(htim);
        }
    }
    return RT_EOK;
}

static rt_err_t drv_pwm_get(TIM_HandleTypeDef *htim, struct rt_pwm_configuration *configuration)
{
    rt_uint32_t tim_clk = get_tim_clk_freq(htim->Instance);
    rt_uint64_t period_ns = (rt_uint64_t)(htim->Init.Prescaler + 1) * (htim->Init.Period + 1) * 1000000000 / tim_clk;
    configuration->period = period_ns;

    rt_uint32_t hal_channel = 0x04 * (configuration->channel - 1);
    configuration->pulse = (__HAL_TIM_GET_COMPARE(htim, hal_channel)) * period_ns / (htim->Init.Period + 1) ;

    return RT_EOK;
}

static rt_err_t drv_pwm_set(TIM_HandleTypeDef *htim, struct rt_pwm_configuration *configuration)
{
    rt_uint64_t tim_clk, psc, arr;
    rt_uint32_t period_hz, pulse;

    tim_clk = get_tim_clk_freq(htim->Instance);

    period_hz = 1000000000 / configuration->period;
    psc = tim_clk / period_hz / 65536 + 1;
    arr = tim_clk / period_hz / psc;

    if (psc > 65536) { LOG_E("Prescaler value is too large."); return -RT_EINVAL; }
    if (arr > 65536) { LOG_E("Period value is too large."); return -RT_EINVAL; }

    htim->Init.Prescaler = psc - 1;
    htim->Init.Period = arr - 1;

    if (HAL_TIM_Base_Init(htim) != HAL_OK) return -RT_ERROR;

    HAL_TIM_MspPostInit(htim);

    pulse = (rt_uint64_t)configuration->pulse * arr / configuration->period;

    rt_uint32_t hal_channel = 0x04 * (configuration->channel - 1);
    TIM_OC_InitTypeDef oc_config;
    oc_config.OCMode = TIM_OCMODE_PWM1;
    oc_config.Pulse = pulse;
    oc_config.OCPolarity = TIM_OCPOLARITY_HIGH;
    oc_config.OCNPolarity = TIM_OCNPOLARITY_HIGH;
    oc_config.OCFastMode = TIM_OCFAST_DISABLE;
    oc_config.OCIdleState = TIM_OCIDLESTATE_RESET;
    oc_config.OCNIdleState = TIM_OCNIDLESTATE_RESET;

    if(HAL_TIM_PWM_ConfigChannel(htim, &oc_config, hal_channel) != HAL_OK)
    {
        return -RT_ERROR;
    }

    return RT_EOK;
}


static rt_err_t drv_pwm_control(struct rt_device_pwm *device, int cmd, void *arg)
{
    struct rt_pwm_configuration *configuration = (struct rt_pwm_configuration *)arg;
    TIM_HandleTypeDef *htim = (TIM_HandleTypeDef *)device->parent.user_data;

    switch (cmd)
    {
    case PWM_CMD_ENABLE:
        return drv_pwm_enable(htim, configuration, RT_TRUE);
    case PWM_CMD_DISABLE:
        return drv_pwm_enable(htim, configuration, RT_FALSE);
    case PWM_CMD_SET:
        return drv_pwm_set(htim, configuration);
    case PWM_CMD_GET:
        return drv_pwm_get(htim, configuration);
    default:
        return -RT_EINVAL;
    }
}

extern void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

static int rt_hw_pwm_init(void)
{
    int i = 0;
    int result = RT_EOK;

    for (i = 0; i < sizeof(stm32_pwm_obj) / sizeof(stm32_pwm_obj[0]); i++)
    {
        stm32_pwm_obj[i].tim_handle.Init.Prescaler = 0;
        stm32_pwm_obj[i].tim_handle.Init.CounterMode = TIM_COUNTERMODE_UP;
        stm32_pwm_obj[i].tim_handle.Init.Period = 0;
        stm32_pwm_obj[i].tim_handle.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
        stm32_pwm_obj[i].tim_handle.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;

        if(HAL_TIM_PWM_Init(&stm32_pwm_obj[i].tim_handle) != HAL_OK)
        {
            LOG_E("%s init failed", stm32_pwm_obj[i].name);
            result = -RT_ERROR;
        }
        else
        {
            HAL_TIM_MspPostInit(&stm32_pwm_obj[i].tim_handle);
            if (rt_device_pwm_register(&stm32_pwm_obj[i].pwm_device, stm32_pwm_obj[i].name, &drv_ops, &stm32_pwm_obj[i].tim_handle) == RT_EOK)
            {
                LOG_D("%s register success", stm32_pwm_obj[i].name);
            }
            else
            {
                LOG_E("%s register failed", stm32_pwm_obj[i].name);
                result = -RT_ERROR;
            }
        }
    }

    return result;
}
INIT_DEVICE_EXPORT(rt_hw_pwm_init);

#endif /* RT_USING_PWM */
