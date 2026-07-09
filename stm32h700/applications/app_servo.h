/* filename: app_servo.h */
/* 舵机控制模块 - 智能药箱项目 */

#ifndef APPLICATIONS_APP_SERVO_H_
#define APPLICATIONS_APP_SERVO_H_

#include <rtthread.h>
#include <rtdevice.h>

/* 舵机角度定义 */
#define SERVO_ANGLE_MIN     0       /* 最小角度 */
#define SERVO_ANGLE_MAX     180     /* 最大角度 */
#define SERVO_ANGLE_OPEN    90      /* 开门角度 */
#define SERVO_ANGLE_CLOSE   0       /* 关门角度 */

/* API函数声明 */
int servo_init(void);
void servo_set_angle(rt_uint8_t angle);
rt_uint8_t servo_get_angle(void);

#endif /* APPLICATIONS_APP_SERVO_H_ */
