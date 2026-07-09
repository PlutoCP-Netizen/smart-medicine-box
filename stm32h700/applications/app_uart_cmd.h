/* filename: app_uart_cmd.h */
/* 串口命令接收模块 - 智能药箱项目 */

#ifndef APPLICATIONS_APP_UART_CMD_H_
#define APPLICATIONS_APP_UART_CMD_H_

#include <rtthread.h>

/* 串口设备名称 (与K230通信) */
#define UART_CMD_DEV_NAME   "uart2"

/* API函数声明 */
int uart_cmd_init(void);

#endif /* APPLICATIONS_APP_UART_CMD_H_ */
