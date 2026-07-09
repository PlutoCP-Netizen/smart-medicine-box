/* filename: app_nfc.h */
/* 高频RFID读写器驱动 - 智能药箱项目 */

#ifndef __APP_NFC_H__
#define __APP_NFC_H__

#include <rtthread.h>

/* NFC读写器配置 */
#define NFC_UART_NAME        "uart3"         /* 串口设备名称 */
#define NFC_UART_BAUD        115200          /* 波特率 */
#define NFC_DEVICE_ADDR      0x30            /* 设备地址 */

/* 命令码定义 */
#define NFC_CMD_READ_ID      0xB0            /* 读卡号 */
#define NFC_CMD_READ_BLOCK   0xB1            /* 读数据块 */
#define NFC_CMD_WRITE_BLOCK  0xB2            /* 写数据块 */

/* 返回状态码 */
#define NFC_OK               0x00            /* 操作成功 */
#define NFC_ERR              0x01            /* 操作失败 */
#define NFC_ERR_TIMEOUT      0xFF            /* 通信超时 */

/* 数据块大小 */
#define NFC_BLOCK_SIZE       16              /* 每个数据块16字节 */
#define NFC_CARD_ID_SIZE     6               /* 卡号长度（2字节卡片类型+4字节卡号）*/

/* ========== API函数声明 ========== */

/* 初始化函数 */
int nfc_init(void);

/* 基础操作 */
rt_uint8_t nfc_read_id(rt_uint8_t *card_id);                                    /* 读卡号 */
rt_uint8_t nfc_read_block(rt_uint8_t block, rt_uint8_t *data);                  /* 读数据块 */
rt_uint8_t nfc_write_block(rt_uint8_t block, const rt_uint8_t *data);           /* 写数据块 */

/* 获取错误信息 */
const char *nfc_get_error_msg(rt_uint8_t err_code);

#endif /* __APP_NFC_H__ */
