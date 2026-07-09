
  #ifndef __APP_MOTOR_H__
  #define __APP_MOTOR_H__

  #include <rtthread.h>

  /* 电机方向定义 */
  #define MOTOR_DIR_FORWARD   1
  #define MOTOR_DIR_REVERSE   0

  /* 药盘配置 (4格药盘，每格90度) */
  #define DRUG_SLOT_COUNT     4           /* 药格数量 */
  #define PULSES_PER_REV      3200        /* 16细分: 200步 x 16 = 3200脉冲/圈 */
  #define PULSES_PER_SLOT     (PULSES_PER_REV / DRUG_SLOT_COUNT)  /* 每格脉冲数: 800 */

  /* API 函数声明 */
  int motor_init(void);
  void motor_enable(void);
  void motor_disable(void);
  void motor_set_direction(rt_bool_t dir);
  void motor_set_speed(rt_uint32_t pulses_per_sec);
  void motor_stop(void);

  /* 角度控制API (智能药箱专用) */
  void motor_rotate_to_slot(rt_uint8_t slot_num);  /* 转到指定药格 (1~4) */
  void motor_rotate_pulses(rt_uint32_t pulses, rt_uint32_t speed_pps);  /* 转动指定脉冲数 */
  rt_uint8_t motor_get_current_slot(void);  /* 获取当前药格位置 */

  #endif /* __APP_MOTOR_H__ */
