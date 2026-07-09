/* filename: app_mq2.h */
/* MQ2烟雾气体传感器驱动 - 智能药箱项目 */

#ifndef APPLICATIONS_APP_MQ2_H_
#define APPLICATIONS_APP_MQ2_H_

#include <rtthread.h>
#include <rtdevice.h>
#include "drv_common.h"

/**
 * @brief MQ2气体传感器驱动
 *
 * ⚠️ 重要警告：MQ2输出0-5V，STM32只能接受0-3.3V！
 *    必须使用分压电路，否则会损坏STM32的ADC引脚！
 *
 * 硬件连接（带分压电路）:
 *   MQ2 AOUT → R1(10kΩ) → [分压点] → PA4 (ADC1_IN18)
 *                           ↓
 *                        R2(20kΩ)
 *                           ↓
 *                          GND
 *
 *   分压比 = R2/(R1+R2) = 20kΩ/30kΩ = 0.667
 *   当MQ2输出5V时，PA4电压 = 5V × 0.667 = 3.33V ✅
 *
 * 电源连接:
 *   - VCC: 5V (MQ2需要5V供电)
 *   - GND: GND (必须与STM32共地)
 *
 * 特性:
 *   - 检测气体: 液化气、丙烷、氢气、甲烷、烟雾等
 *   - MQ2输出电压: 0~5V (浓度越高电压越高)
 *   - 预热时间: 24小时 (快速测试可用20秒)
 *   - 响应时间: <10秒
 */

/* ADC设备名称 */
#define MQ2_ADC_DEV_NAME    "adc1"
#define MQ2_ADC_CHANNEL     18      /* PA4 -> ADC1_IN18 */

/* 参考电压 (mV) */
#define MQ2_VREF_MV         3300    /* STM32H7内部参考电压3.3V */

/* 分压电路参数 */
#define MQ2_USE_DIVIDER     1       /* 1=使用分压电路, 0=直接连接(危险!) */
#define MQ2_DIVIDER_RATIO   0.667f  /* 分压比 = R2/(R1+R2) = 20kΩ/30kΩ */
#define MQ2_MAX_VOLTAGE_MV  5000    /* MQ2最大输出电压5V */

/* 气体浓度阈值 (ppm) */
#define MQ2_THRESHOLD_LOW   50      /* 低浓度阈值 */
#define MQ2_THRESHOLD_MID   150     /* 中浓度阈值 */
#define MQ2_THRESHOLD_HIGH  250     /* 高浓度阈值 */

/* 气体浓度等级 */
typedef enum {
    MQ2_LEVEL_SAFE = 0,     /* 安全 */
    MQ2_LEVEL_LOW,          /* 低浓度 */
    MQ2_LEVEL_MID,          /* 中浓度 */
    MQ2_LEVEL_HIGH,         /* 高浓度 */
    MQ2_LEVEL_DANGER        /* 危险 */
} mq2_level_t;

/* MQ2数据结构 */
typedef struct {
    rt_uint32_t adc_value;      /* ADC原始值 (0-4095) */
    rt_uint32_t voltage_mv;     /* 电压值 (mV) */
    rt_uint32_t gas_ppm;        /* 气体浓度 (ppm) */
    mq2_level_t level;          /* 浓度等级 */
} mq2_data_t;

/**
 * @brief 初始化MQ2传感器
 * @return RT_EOK-成功, 其他-失败
 */
int mq2_init(void);

/**
 * @brief 读取MQ2气体浓度
 * @param data 数据结构指针
 * @return RT_EOK-成功, 其他-失败
 */
rt_err_t mq2_read_data(mq2_data_t *data);

/**
 * @brief 获取浓度等级描述
 * @param level 浓度等级
 * @return 等级描述字符串
 */
const char* mq2_get_level_string(mq2_level_t level);

#endif /* APPLICATIONS_APP_MQ2_H_ */
