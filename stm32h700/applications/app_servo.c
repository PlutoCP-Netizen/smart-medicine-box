/* filename: app_servo.c */
/* 舵机控制模块 - 智能药箱项目 */

#include "app_servo.h"
#include <rtthread.h>
#include <rtdevice.h>
#include <stdlib.h>
#include "drv_common.h"

/* PWM设备配置 */
#define SERVO_PWM_DEV_NAME  "pwm2"      /* PWM设备名称 (TIM2) */
#define SERVO_PWM_CHANNEL   1           /* PWM通道 */

/* 舵机PWM参数 (单位: 纳秒) */
#define SERVO_PWM_PERIOD    20000000    /* 周期20ms = 50Hz */
#define SERVO_PULSE_MIN     500000      /* 0度: 0.5ms */
#define SERVO_PULSE_MAX     2500000     /* 180度: 2.5ms */

/* 模块私有变量 */
static struct rt_device_pwm *servo_pwm_dev = RT_NULL;
static rt_uint8_t current_angle = 0;

/**
 * @brief 角度转换为脉宽
 * @param angle 角度值 (0-180)
 * @return 脉宽值 (纳秒)
 */
static rt_uint32_t angle_to_pulse(rt_uint8_t angle)
{
    if (angle > SERVO_ANGLE_MAX)
        angle = SERVO_ANGLE_MAX;

    /* 线性映射: 0度->0.5ms, 180度->2.5ms */
    return SERVO_PULSE_MIN + (rt_uint32_t)(angle * (SERVO_PULSE_MAX - SERVO_PULSE_MIN) / SERVO_ANGLE_MAX);
}

/**
 * @brief 舵机初始化
 * @return 0成功, -1失败
 */
int servo_init(void)
{
    /* 查找PWM设备 */
    servo_pwm_dev = (struct rt_device_pwm *)rt_device_find(SERVO_PWM_DEV_NAME);
    if (servo_pwm_dev == RT_NULL)
    {
        rt_kprintf("[Servo] PWM device '%s' not found!\n", SERVO_PWM_DEV_NAME);
        return -1;
    }

    /* 设置PWM周期和初始脉宽 (关闭状态) */
    rt_pwm_set(servo_pwm_dev, SERVO_PWM_CHANNEL, SERVO_PWM_PERIOD, angle_to_pulse(SERVO_ANGLE_CLOSE));
    rt_pwm_enable(servo_pwm_dev, SERVO_PWM_CHANNEL);

    current_angle = SERVO_ANGLE_CLOSE;
    rt_kprintf("[Servo] Initialized, angle=%d\n", current_angle);

    return 0;
}

/**
 * @brief 设置舵机角度
 * @param angle 目标角度 (0-180)
 */
void servo_set_angle(rt_uint8_t angle)
{
    if (servo_pwm_dev == RT_NULL)
    {
        rt_kprintf("[Servo ERR] Not initialized!\n");
        return;
    }

    if (angle > SERVO_ANGLE_MAX)
        angle = SERVO_ANGLE_MAX;

    rt_uint32_t pulse = angle_to_pulse(angle);
    rt_pwm_set(servo_pwm_dev, SERVO_PWM_CHANNEL, SERVO_PWM_PERIOD, pulse);

    current_angle = angle;
    rt_kprintf("[Servo] Angle set to %d\n", angle);
}

/**
 * @brief 获取当前舵机角度
 * @return 当前角度值
 */
rt_uint8_t servo_get_angle(void)
{
    return current_angle;
}

/* Finsh命令: 测试舵机 */
#ifdef RT_USING_FINSH
#include <finsh.h>

static void servo_test(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("Usage: servo_test <angle>\n");
        rt_kprintf("  angle: 0-180\n");
        return;
    }

    int angle = atoi(argv[1]);
    servo_set_angle((rt_uint8_t)angle);
}
MSH_CMD_EXPORT(servo_test, Test servo angle);
#endif
