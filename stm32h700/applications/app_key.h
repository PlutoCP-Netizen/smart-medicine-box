/* filename: app_key.h */

#ifndef __APP_KEY_H__
#define __APP_KEY_H__

#include <rtthread.h>

// 定义按键消息值
#define KEY0_PRESS      1
// ...可以扩展其他按键

/* 函数声明 */
int Key_Hw_Init(void);

#endif
