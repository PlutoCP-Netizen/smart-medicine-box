/* filename: app_fingerprint.h */
/* AS608指纹模块驱动 - 智能药箱项目 */

#ifndef __APP_FINGERPRINT_H__
#define __APP_FINGERPRINT_H__

#include <rtthread.h>

/* AS608模块配置 */
#define FP_UART_NAME        "uart7"         /* 串口设备名称 */
#define FP_UART_BAUD        57600           /* 波特率 */
#define FP_DEFAULT_ADDR     0xFFFFFFFF      /* 默认模块地址 */

/* 缓冲区ID定义 */
#define FP_BUFFER1          0x01
#define FP_BUFFER2          0x02

/* 指纹库配置 */
#define FP_MAX_FINGER       100             /* 最大指纹数量 */

/* 返回状态码 */
#define FP_OK               0x00            /* 操作成功 */
#define FP_ERR_RECV         0x01            /* 数据包接收错误 */
#define FP_ERR_NO_FINGER    0x02            /* 传感器上没有手指 */
#define FP_ERR_ENROLL       0x03            /* 录入指纹图像失败 */
#define FP_ERR_DRY          0x04            /* 指纹太干或太淡 */
#define FP_ERR_WET          0x05            /* 指纹太湿或太糊 */
#define FP_ERR_DISORDER     0x06            /* 指纹图像太乱 */
#define FP_ERR_FEATURE      0x07            /* 指纹特征点太少 */
#define FP_ERR_NOT_MATCH    0x08            /* 指纹不匹配 */
#define FP_ERR_NOT_FOUND    0x09            /* 没有搜索到指纹 */
#define FP_ERR_MERGE        0x0A            /* 特征合并失败 */
#define FP_ERR_TIMEOUT      0xFF            /* 通信超时 */

/* 搜索结果结构体 */
typedef struct
{
    rt_uint16_t page_id;        /* 指纹ID */
    rt_uint16_t match_score;    /* 匹配得分 */
} fp_search_result_t;

/* 系统参数结构体 */
typedef struct
{
    rt_uint16_t lib_size;       /* 指纹库容量 */
    rt_uint8_t  sec_level;      /* 安全等级 */
    rt_uint32_t dev_addr;       /* 设备地址 */
    rt_uint8_t  packet_size;    /* 数据包大小 */
    rt_uint8_t  baud_rate;      /* 波特率等级 */
} fp_sys_para_t;

/* ========== API函数声明 ========== */

/* 初始化函数 */
int fingerprint_init(void);

/* 基础操作 */
rt_uint8_t fp_get_image(void);                              /* 录取指纹图像 */
rt_uint8_t fp_gen_char(rt_uint8_t buffer_id);               /* 生成特征 */
rt_uint8_t fp_match(void);                                  /* 精确比对 */
rt_uint8_t fp_reg_model(void);                              /* 合并特征生成模板 */

/* 指纹库操作 */
rt_uint8_t fp_store_char(rt_uint8_t buffer_id, rt_uint16_t page_id);  /* 存储模板 */
rt_uint8_t fp_delete_char(rt_uint16_t page_id, rt_uint16_t count);    /* 删除模板 */
rt_uint8_t fp_empty(void);                                            /* 清空指纹库 */

/* 搜索功能 */
rt_uint8_t fp_search(rt_uint8_t buffer_id, rt_uint16_t start_page,
                     rt_uint16_t page_num, fp_search_result_t *result);
rt_uint8_t fp_high_speed_search(rt_uint8_t buffer_id, rt_uint16_t start_page,
                                rt_uint16_t page_num, fp_search_result_t *result);

/* 系统功能 */
rt_uint8_t fp_read_sys_para(fp_sys_para_t *para);           /* 读取系统参数 */
rt_uint8_t fp_get_valid_num(rt_uint16_t *count);            /* 获取有效指纹数 */
rt_uint8_t fp_handshake(void);                              /* 握手检测 */

/* 高级功能 (智能药箱专用) */
rt_uint8_t fp_enroll_finger(rt_uint16_t page_id);           /* 录入指纹(完整流程) */
rt_uint8_t fp_verify_finger(fp_search_result_t *result);    /* 验证指纹(完整流程) */

/* 状态检测 */
rt_bool_t fp_check_finger(void);                            /* 检测是否有手指按压 */

/* 获取错误信息 */
const char *fp_get_error_msg(rt_uint8_t err_code);

#endif /* __APP_FINGERPRINT_H__ */
