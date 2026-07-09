/* filename: app_motor.c */

#include "bsp_system.h"
#include <stdlib.h> // for atoi

/*
 * =========================================================================
 *  硬件连接定义 (TIM3 普通定时器方案)
 * =========================================================================
 *  - DIR (方向) -> PA0  (由 CubeMX 在 gpio.c 中配置为 Output)
 *  - EN  (使能) -> PA1  (由 CubeMX 在 gpio.c 中配置为 Output)
 *  - STEP(脉冲) -> PA6  (由 CubeMX 在 tim.c 中配置为 TIM3_CH1)
 * -------------------------------------------------------------------------
 */
#define MOTOR_DIR_PIN      GET_PIN(A, 0)
#define MOTOR_EN_PIN       GET_PIN(A, 1)
#define MOTOR_PWM_DEVICE   "pwm3"            // TIM3 在RT-Thread中注册为 "pwm3"
#define MOTOR_PWM_CHANNEL  1                 // TIM3 的 Channel 1

/* --- 内部变量 --- */
static struct rt_device_pwm *pwm_dev = RT_NULL;

int motor_init(void)
{
    // 1. 初始化控制引脚
    //    注意：这些引脚的模式已由MX_GPIO_Init()统一配置。
    //    这里的 rt_pin_mode 调用是为确保RT-Thread的pin设备状态同步，属于良好实践。
    rt_pin_mode(MOTOR_DIR_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(MOTOR_EN_PIN, PIN_MODE_OUTPUT);
    motor_disable(); // 默认失能
    rt_pin_write(MOTOR_DIR_PIN, PIN_LOW); // 默认正转方向

    // 2. 查找PWM设备
    pwm_dev = (struct rt_device_pwm *)rt_device_find(MOTOR_PWM_DEVICE);
    if (pwm_dev == RT_NULL)
    {
        rt_kprintf("\n[Motor ERR] PWM device '%s' not found!\n", MOTOR_PWM_DEVICE);
        rt_kprintf("  - Please check RT-Thread settings enabled 'TIM1 PWM' driver.\n");
        rt_kprintf("  - Also check if drv_pwm.c is correctly initializing TIM1.\n");
        return -RT_ERROR;
    }

    /* 3. 打印诊断信息，方便核对 */
    rt_kprintf("\n--- Motor Control Initialized ---\n");
    rt_kprintf(" > PWM Device: %s (Channel %d)\n", MOTOR_PWM_DEVICE, MOTOR_PWM_CHANNEL);
    rt_kprintf(" > STEP Pin  : PA6 (TIM3_CH1) <-- 普通定时器，无需MOE\n");
    rt_kprintf(" > DIR Pin   : PA0\n");
    rt_kprintf(" > EN Pin    : PA1\n");
    rt_kprintf("---------------------------------\n");

    return RT_EOK;
}
INIT_APP_EXPORT(motor_init);


void motor_enable(void)
{
    rt_pin_write(MOTOR_EN_PIN, PIN_HIGH); // D36A驱动器高电平使能（EN=1转通）
}

void motor_disable(void)
{
    rt_pin_write(MOTOR_EN_PIN, PIN_LOW); // D36A驱动器低电平失能（EN=0断转通）
}

void motor_set_direction(rt_bool_t dir)
{
    rt_pin_write(MOTOR_DIR_PIN, (dir == MOTOR_DIR_FORWARD) ? PIN_LOW : PIN_HIGH);
}


void motor_set_speed(rt_uint32_t pulses_per_sec)
{
    if (pwm_dev == RT_NULL)
    {
        rt_kprintf("[Motor ERR] motor_set_speed called, but pwm_dev is NULL!\n");
        return;
    }

    if (pulses_per_sec == 0)
    {
        motor_stop();
        return;
    }

    /* PWM占空比对于步进电机驱动器通常不重要，50%即可 */
    rt_uint32_t period_ns = 1000000000 / pulses_per_sec;
    rt_uint32_t pulse_ns = period_ns / 2;

    rt_err_t set_err = rt_pwm_set(pwm_dev, MOTOR_PWM_CHANNEL, period_ns, pulse_ns);
    if (set_err != RT_EOK)
    {
        rt_kprintf("[Motor ERR] rt_pwm_set failed! Error code: %d\n", set_err);
        return;
    }

    rt_err_t enable_err = rt_pwm_enable(pwm_dev, MOTOR_PWM_CHANNEL);
    if (enable_err != RT_EOK)
    {
        rt_kprintf("[Motor ERR] rt_pwm_enable failed! Error code: %d\n", enable_err);
    }
}


void motor_stop(void)
{
    if (pwm_dev != RT_NULL)
    {
        rt_pwm_disable(pwm_dev, MOTOR_PWM_CHANNEL);
    }
}

#ifdef RT_USING_FINSH
#include <finsh.h>

/* MSH/Finsh 测试命令 */
void motor_test(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("Usage:\n");
        rt_kprintf(" motor_test enable         - Enable driver (LOW for D36A)\n");
        rt_kprintf(" motor_test disable        - Disable driver (HIGH for D36A)\n");
        rt_kprintf(" motor_test dir <0|1>      - Set direction (0=REV, 1=FWD)\n");
        rt_kprintf(" motor_test speed <pps>    - Set speed in pulses per second\n");
        rt_kprintf(" motor_test stop           - Stop pulse output\n");
        return;
    }

    if (rt_strcmp(argv[1], "enable") == 0)      { motor_enable(); rt_kprintf("Motor enabled.\n"); }
    else if (rt_strcmp(argv[1], "disable") == 0) { motor_disable(); rt_kprintf("Motor disabled.\n"); }
    else if (rt_strcmp(argv[1], "stop") == 0)    { motor_stop(); rt_kprintf("Motor stopped.\n"); }
    else if (rt_strcmp(argv[1], "dir") == 0 && argc == 3)
    {
        motor_set_direction(atoi(argv[2]));
        rt_kprintf("Set direction to %d.\n", atoi(argv[2]));
    }
    else if (rt_strcmp(argv[1], "speed") == 0 && argc == 3)
    {
        rt_uint32_t speed = atoi(argv[2]);
        motor_set_speed(speed);
        rt_kprintf("Set motor speed to %d pps.\n", speed);
    }
    else { rt_kprintf("Invalid command. See 'motor_test'.\n"); }
}
MSH_CMD_EXPORT(motor_test, test stepper motor);

/* --- 药盘位置跟踪 --- */
static rt_uint8_t current_slot = 1;  /* 当前药格位置 (1~4) */

/**
 * @brief 转动指定脉冲数
 * @param pulses 脉冲数
 * @param speed_pps 速度(脉冲/秒)
 */
void motor_rotate_pulses(rt_uint32_t pulses, rt_uint32_t speed_pps)
{
    if (pulses == 0 || speed_pps == 0) return;

    /* 计算转动时间(毫秒) */
    rt_uint32_t duration_ms = (pulses * 1000) / speed_pps;

    motor_enable();
    motor_set_speed(speed_pps);
    rt_thread_mdelay(duration_ms);
    motor_stop();
    motor_disable();
}

/**
 * @brief 转到指定药格
 * @param slot_num 药格编号 (1~4)
 */
void motor_rotate_to_slot(rt_uint8_t slot_num)
{
    if (slot_num < 1 || slot_num > DRUG_SLOT_COUNT)
    {
        rt_kprintf("[Motor] Invalid slot number: %d (valid: 1~%d)\n", slot_num, DRUG_SLOT_COUNT);
        return;
    }

    if (slot_num == current_slot)
    {
        rt_kprintf("[Motor] Already at slot %d\n", slot_num);
        return;
    }

    /* 计算需要转动的格数 (正向转动) */
    rt_int8_t slots_to_move = slot_num - current_slot;
    if (slots_to_move < 0) slots_to_move += DRUG_SLOT_COUNT;

    rt_uint32_t pulses = slots_to_move * PULSES_PER_SLOT;

    rt_kprintf("[Motor] Rotating from slot %d to slot %d (%d pulses)\n",
               current_slot, slot_num, pulses);

    motor_set_direction(MOTOR_DIR_FORWARD);
    motor_rotate_pulses(pulses, 800);  /* 800pps 中速转动 */

    current_slot = slot_num;
    rt_kprintf("[Motor] Arrived at slot %d\n", current_slot);
}

/**
 * @brief 获取当前药格位置
 */
rt_uint8_t motor_get_current_slot(void)
{
    return current_slot;
}
#endif /* RT_USING_FINSH */
