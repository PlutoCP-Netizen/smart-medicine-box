/* filename: app_fingerprint.c */
/* AS608指纹模块驱动 - 智能药箱项目 */

#include "bsp_system.h"
#include <string.h>

/*
 * =========================================================================
 *  硬件连接定义
 * =========================================================================
 *  - TX  -> PE8  (UART7_TX -> 模块RXD)
 *  - RX  -> PE7  (UART7_RX <- 模块TXD)
 *  - WAK -> PE9  (手指检测引脚)
 * -------------------------------------------------------------------------
 */
#define FP_WAK_PIN          GET_PIN(E, 9)

/* 接收缓冲区 */
#define FP_RX_BUF_SIZE      256
static rt_uint8_t fp_rx_buf[FP_RX_BUF_SIZE];
static rt_uint16_t fp_rx_len = 0;

/* 串口设备 */
static rt_device_t fp_uart_dev = RT_NULL;
static rt_sem_t fp_rx_sem = RT_NULL;

/* 模块地址 */
static rt_uint32_t fp_addr = FP_DEFAULT_ADDR;

/* ========== 内部函数 ========== */

/**
 * @brief 串口接收回调
 */
static rt_err_t fp_uart_rx_callback(rt_device_t dev, rt_size_t size)
{
    rt_sem_release(fp_rx_sem);
    return RT_EOK;
}

/**
 * @brief 发送单字节
 */
static void fp_send_byte(rt_uint8_t data)
{
    rt_device_write(fp_uart_dev, 0, &data, 1);
}

/**
 * @brief 发送包头 (0xEF 0x01)
 */
static void fp_send_head(void)
{
    fp_send_byte(0xEF);
    fp_send_byte(0x01);
}

/**
 * @brief 发送地址 (4字节)
 */
static void fp_send_addr(void)
{
    fp_send_byte((fp_addr >> 24) & 0xFF);
    fp_send_byte((fp_addr >> 16) & 0xFF);
    fp_send_byte((fp_addr >> 8) & 0xFF);
    fp_send_byte(fp_addr & 0xFF);
}

/**
 * @brief 发送包标识
 */
static void fp_send_flag(rt_uint8_t flag)
{
    fp_send_byte(flag);
}

/**
 * @brief 发送包长度
 */
static void fp_send_length(rt_uint16_t length)
{
    fp_send_byte((length >> 8) & 0xFF);
    fp_send_byte(length & 0xFF);
}

/**
 * @brief 发送校验和
 */
static void fp_send_check(rt_uint16_t check)
{
    fp_send_byte((check >> 8) & 0xFF);
    fp_send_byte(check & 0xFF);
}

/**
 * @brief 等待并接收应答包
 * @param timeout_ms 超时时间(毫秒)
 * @return 应答包数据指针，失败返回RT_NULL
 */
static rt_uint8_t *fp_wait_response(rt_uint32_t timeout_ms)
{
    rt_uint32_t start_tick = rt_tick_get();
    rt_size_t read_len;

    fp_rx_len = 0;
    rt_memset(fp_rx_buf, 0, FP_RX_BUF_SIZE);

    while ((rt_tick_get() - start_tick) < rt_tick_from_millisecond(timeout_ms))
    {
        /* 等待信号量，表示有数据到达 (100ms超时) */
        if (rt_sem_take(fp_rx_sem, rt_tick_from_millisecond(100)) == RT_EOK)
        {
            /* 读取所有可用数据 */
            while ((read_len = rt_device_read(fp_uart_dev, -1,
                   &fp_rx_buf[fp_rx_len], FP_RX_BUF_SIZE - fp_rx_len)) > 0)
            {
                fp_rx_len += read_len;

                /* 检查是否收到足够的数据来解析包头 */
                if (fp_rx_len >= 9)
                {
                    /* 验证包头 */
                    if (fp_rx_buf[0] == 0xEF && fp_rx_buf[1] == 0x01)
                    {
                        /* 获取包长度 */
                        rt_uint16_t pkg_len = (fp_rx_buf[7] << 8) | fp_rx_buf[8];
                        rt_uint16_t total_len = 9 + pkg_len;

                        /* 检查是否收到完整包 */
                        if (fp_rx_len >= total_len)
                        {
                            return fp_rx_buf;
                        }
                    }
                }

                /* 短暂延时，让更多数据到达 */
                rt_thread_mdelay(10);
            }
        }
    }

    return RT_NULL;
}

/* ========== API实现 ========== */

/**
 * @brief 指纹模块初始化
 */
int fingerprint_init(void)
{
    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;

    /* 初始化WAK引脚 */
    rt_pin_mode(FP_WAK_PIN, PIN_MODE_INPUT);

    /* 查找串口设备 */
    fp_uart_dev = rt_device_find(FP_UART_NAME);
    if (fp_uart_dev == RT_NULL)
    {
        rt_kprintf("\n[Fingerprint ERR] UART device '%s' not found!\n", FP_UART_NAME);
        return -RT_ERROR;
    }

    /* 配置串口参数 */
    config.baud_rate = FP_UART_BAUD;
    config.data_bits = DATA_BITS_8;
    config.stop_bits = STOP_BITS_1;
    config.parity = PARITY_NONE;
    rt_device_control(fp_uart_dev, RT_DEVICE_CTRL_CONFIG, &config);

    /* 创建接收信号量 */
    fp_rx_sem = rt_sem_create("fp_rx", 0, RT_IPC_FLAG_FIFO);
    if (fp_rx_sem == RT_NULL)
    {
        rt_kprintf("[Fingerprint ERR] Semaphore creation failed!\n");
        return -RT_ERROR;
    }

    /* 打开串口设备 */
    if (rt_device_open(fp_uart_dev, RT_DEVICE_FLAG_INT_RX) != RT_EOK)
    {
        rt_kprintf("[Fingerprint ERR] Failed to open UART device!\n");
        return -RT_ERROR;
    }

    /* 设置接收回调 */
    rt_device_set_rx_indicate(fp_uart_dev, fp_uart_rx_callback);

    /* 打印初始化信息 */
    rt_kprintf("\n--- Fingerprint Module Initialized ---\n");
    rt_kprintf(" > UART Device: %s (Baud: %d)\n", FP_UART_NAME, FP_UART_BAUD);
    rt_kprintf(" > WAK Pin    : PE9\n");
    rt_kprintf("--------------------------------------\n");

    return RT_EOK;
}
INIT_APP_EXPORT(fingerprint_init);

/**
 * @brief 录取指纹图像
 */
rt_uint8_t fp_get_image(void)
{
    rt_uint16_t checksum;
    rt_uint8_t *response;

    fp_send_head();
    fp_send_addr();
    fp_send_flag(0x01);
    fp_send_length(0x03);
    fp_send_byte(0x01);  /* 命令码 */
    checksum = 0x01 + 0x03 + 0x01;
    fp_send_check(checksum);

    response = fp_wait_response(2000);
    if (response)
        return response[9];
    else
        return FP_ERR_TIMEOUT;
}

/**
 * @brief 生成特征
 */
rt_uint8_t fp_gen_char(rt_uint8_t buffer_id)
{
    rt_uint16_t checksum;
    rt_uint8_t *response;

    fp_send_head();
    fp_send_addr();
    fp_send_flag(0x01);
    fp_send_length(0x04);
    fp_send_byte(0x02);  /* 命令码 */
    fp_send_byte(buffer_id);
    checksum = 0x01 + 0x04 + 0x02 + buffer_id;
    fp_send_check(checksum);

    response = fp_wait_response(2000);
    if (response)
        return response[9];
    else
        return FP_ERR_TIMEOUT;
}

/**
 * @brief 精确比对
 */
rt_uint8_t fp_match(void)
{
    rt_uint16_t checksum;
    rt_uint8_t *response;

    fp_send_head();
    fp_send_addr();
    fp_send_flag(0x01);
    fp_send_length(0x03);
    fp_send_byte(0x03);  /* 命令码 */
    checksum = 0x01 + 0x03 + 0x03;
    fp_send_check(checksum);

    response = fp_wait_response(2000);
    if (response)
        return response[9];
    else
        return FP_ERR_TIMEOUT;
}

/**
 * @brief 合并特征生成模板
 */
rt_uint8_t fp_reg_model(void)
{
    rt_uint16_t checksum;
    rt_uint8_t *response;

    fp_send_head();
    fp_send_addr();
    fp_send_flag(0x01);
    fp_send_length(0x03);
    fp_send_byte(0x05);  /* 命令码 */
    checksum = 0x01 + 0x03 + 0x05;
    fp_send_check(checksum);

    response = fp_wait_response(2000);
    if (response)
        return response[9];
    else
        return FP_ERR_TIMEOUT;
}

/**
 * @brief 存储模板
 */
rt_uint8_t fp_store_char(rt_uint8_t buffer_id, rt_uint16_t page_id)
{
    rt_uint16_t checksum;
    rt_uint8_t *response;

    fp_send_head();
    fp_send_addr();
    fp_send_flag(0x01);
    fp_send_length(0x06);
    fp_send_byte(0x06);  /* 命令码 */
    fp_send_byte(buffer_id);
    fp_send_byte((page_id >> 8) & 0xFF);
    fp_send_byte(page_id & 0xFF);
    checksum = 0x01 + 0x06 + 0x06 + buffer_id + (page_id >> 8) + (page_id & 0xFF);
    fp_send_check(checksum);

    response = fp_wait_response(2000);
    if (response)
        return response[9];
    else
        return FP_ERR_TIMEOUT;
}

/**
 * @brief 删除模板
 */
rt_uint8_t fp_delete_char(rt_uint16_t page_id, rt_uint16_t count)
{
    rt_uint16_t checksum;
    rt_uint8_t *response;

    fp_send_head();
    fp_send_addr();
    fp_send_flag(0x01);
    fp_send_length(0x07);
    fp_send_byte(0x0C);  /* 命令码 */
    fp_send_byte((page_id >> 8) & 0xFF);
    fp_send_byte(page_id & 0xFF);
    fp_send_byte((count >> 8) & 0xFF);
    fp_send_byte(count & 0xFF);
    checksum = 0x01 + 0x07 + 0x0C + (page_id >> 8) + (page_id & 0xFF) + (count >> 8) + (count & 0xFF);
    fp_send_check(checksum);

    response = fp_wait_response(2000);
    if (response)
        return response[9];
    else
        return FP_ERR_TIMEOUT;
}

/**
 * @brief 清空指纹库
 */
rt_uint8_t fp_empty(void)
{
    rt_uint16_t checksum;
    rt_uint8_t *response;

    fp_send_head();
    fp_send_addr();
    fp_send_flag(0x01);
    fp_send_length(0x03);
    fp_send_byte(0x0D);  /* 命令码 */
    checksum = 0x01 + 0x03 + 0x0D;
    fp_send_check(checksum);

    response = fp_wait_response(2000);
    if (response)
        return response[9];
    else
        return FP_ERR_TIMEOUT;
}

/**
 * @brief 高速搜索指纹
 */
rt_uint8_t fp_high_speed_search(rt_uint8_t buffer_id, rt_uint16_t start_page,
                                 rt_uint16_t page_num, fp_search_result_t *result)
{
    rt_uint16_t checksum;
    rt_uint8_t *response;

    fp_send_head();
    fp_send_addr();
    fp_send_flag(0x01);
    fp_send_length(0x08);
    fp_send_byte(0x1B);  /* 命令码 */
    fp_send_byte(buffer_id);
    fp_send_byte((start_page >> 8) & 0xFF);
    fp_send_byte(start_page & 0xFF);
    fp_send_byte((page_num >> 8) & 0xFF);
    fp_send_byte(page_num & 0xFF);
    checksum = 0x01 + 0x08 + 0x1B + buffer_id +
               (start_page >> 8) + (start_page & 0xFF) +
               (page_num >> 8) + (page_num & 0xFF);
    fp_send_check(checksum);

    response = fp_wait_response(2000);
    if (response)
    {
        if (result)
        {
            result->page_id = (response[10] << 8) | response[11];
            result->match_score = (response[12] << 8) | response[13];
        }
        return response[9];
    }
    return FP_ERR_TIMEOUT;
}

/**
 * @brief 搜索指纹
 */
rt_uint8_t fp_search(rt_uint8_t buffer_id, rt_uint16_t start_page,
                     rt_uint16_t page_num, fp_search_result_t *result)
{
    rt_uint16_t checksum;
    rt_uint8_t *response;

    fp_send_head();
    fp_send_addr();
    fp_send_flag(0x01);
    fp_send_length(0x08);
    fp_send_byte(0x04);  /* 命令码 */
    fp_send_byte(buffer_id);
    fp_send_byte((start_page >> 8) & 0xFF);
    fp_send_byte(start_page & 0xFF);
    fp_send_byte((page_num >> 8) & 0xFF);
    fp_send_byte(page_num & 0xFF);
    checksum = 0x01 + 0x08 + 0x04 + buffer_id +
               (start_page >> 8) + (start_page & 0xFF) +
               (page_num >> 8) + (page_num & 0xFF);
    fp_send_check(checksum);

    response = fp_wait_response(2000);
    if (response)
    {
        if (result)
        {
            result->page_id = (response[10] << 8) | response[11];
            result->match_score = (response[12] << 8) | response[13];
        }
        return response[9];
    }
    return FP_ERR_TIMEOUT;
}

/**
 * @brief 获取有效指纹数量
 */
rt_uint8_t fp_get_valid_num(rt_uint16_t *count)
{
    rt_uint16_t checksum;
    rt_uint8_t *response;

    fp_send_head();
    fp_send_addr();
    fp_send_flag(0x01);
    fp_send_length(0x03);
    fp_send_byte(0x1D);  /* 命令码 */
    checksum = 0x01 + 0x03 + 0x1D;
    fp_send_check(checksum);

    response = fp_wait_response(2000);
    if (response)
    {
        if (count)
            *count = (response[10] << 8) | response[11];
        return response[9];
    }
    return FP_ERR_TIMEOUT;
}

/**
 * @brief 握手检测
 */
rt_uint8_t fp_handshake(void)
{
    fp_send_head();
    fp_send_addr();
    fp_send_byte(0x01);
    fp_send_byte(0x00);
    fp_send_byte(0x00);

    rt_thread_mdelay(200);

    if (fp_rx_len > 0 && fp_rx_buf[0] == 0xEF && fp_rx_buf[1] == 0x01)
    {
        return FP_OK;
    }
    return FP_ERR_TIMEOUT;
}

/**
 * @brief 检测是否有手指按压
 */
rt_bool_t fp_check_finger(void)
{
    return (rt_pin_read(FP_WAK_PIN) == PIN_HIGH) ? RT_TRUE : RT_FALSE;
}

/**
 * @brief 录入指纹(完整流程)
 */
rt_uint8_t fp_enroll_finger(rt_uint16_t page_id)
{
    rt_uint8_t ret;

    rt_kprintf("[FP] Please press finger for first enrollment...\n");

    /* 第一次录入 */
    ret = fp_get_image();
    if (ret != FP_OK) return ret;

    ret = fp_gen_char(FP_BUFFER1);
    if (ret != FP_OK) return ret;

    rt_kprintf("[FP] First enrollment success, press again...\n");
    rt_thread_mdelay(1000);

    /* 第二次录入 */
    ret = fp_get_image();
    if (ret != FP_OK) return ret;

    ret = fp_gen_char(FP_BUFFER2);
    if (ret != FP_OK) return ret;

    /* 比对两次特征 */
    ret = fp_match();
    if (ret != FP_OK)
    {
        rt_kprintf("[FP] Two fingerprints do not match!\n");
        return ret;
    }

    /* 合并生成模板 */
    ret = fp_reg_model();
    if (ret != FP_OK) return ret;

    /* 存储模板 */
    ret = fp_store_char(FP_BUFFER2, page_id);
    if (ret == FP_OK)
    {
        rt_kprintf("[FP] Fingerprint enrolled successfully! ID=%d\n", page_id);
    }

    return ret;
}

/**
 * @brief 验证指纹(完整流程)
 */
rt_uint8_t fp_verify_finger(fp_search_result_t *result)
{
    rt_uint8_t ret;

    /* 录取图像 */
    ret = fp_get_image();
    if (ret != FP_OK) return ret;

    /* 生成特征 */
    ret = fp_gen_char(FP_BUFFER1);
    if (ret != FP_OK) return ret;

    /* 高速搜索 */
    ret = fp_high_speed_search(FP_BUFFER1, 0, FP_MAX_FINGER, result);

    return ret;
}

/**
 * @brief 获取错误信息
 */
const char *fp_get_error_msg(rt_uint8_t err_code)
{
    switch (err_code)
    {
    case FP_OK:             return "OK";
    case FP_ERR_RECV:       return "Packet receive error";
    case FP_ERR_NO_FINGER:  return "No finger detected";
    case FP_ERR_ENROLL:     return "Enroll failed";
    case FP_ERR_DRY:        return "Finger too dry";
    case FP_ERR_WET:        return "Finger too wet";
    case FP_ERR_DISORDER:   return "Image too messy";
    case FP_ERR_FEATURE:    return "Too few features";
    case FP_ERR_NOT_MATCH:  return "Fingerprint not match";
    case FP_ERR_NOT_FOUND:  return "Fingerprint not found";
    case FP_ERR_MERGE:      return "Merge failed";
    case FP_ERR_TIMEOUT:    return "Communication timeout";
    default:                return "Unknown error";
    }
}

/* ========== Finsh测试命令 ========== */
#ifdef RT_USING_FINSH
#include <finsh.h>
#include <stdlib.h>

static void fp_test(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("Usage:\n");
        rt_kprintf("  fp_test check       - Check finger presence\n");
        rt_kprintf("  fp_test enroll <id> - Enroll fingerprint (id: 0-99)\n");
        rt_kprintf("  fp_test verify      - Verify fingerprint\n");
        rt_kprintf("  fp_test delete <id> - Delete fingerprint\n");
        rt_kprintf("  fp_test empty       - Clear all fingerprints\n");
        rt_kprintf("  fp_test count       - Get valid fingerprint count\n");
        return;
    }

    if (rt_strcmp(argv[1], "check") == 0)
    {
        rt_kprintf("[FP] Finger %s\n", fp_check_finger() ? "detected" : "not detected");
    }
    else if (rt_strcmp(argv[1], "enroll") == 0 && argc == 3)
    {
        rt_uint16_t id = atoi(argv[2]);
        rt_uint8_t ret = fp_enroll_finger(id);
        rt_kprintf("[FP] Enroll result: %s\n", fp_get_error_msg(ret));
    }
    else if (rt_strcmp(argv[1], "verify") == 0)
    {
        fp_search_result_t result;
        rt_uint8_t ret = fp_verify_finger(&result);
        if (ret == FP_OK)
        {
            rt_kprintf("[FP] Verified! ID=%d, Score=%d\n", result.page_id, result.match_score);
        }
        else
        {
            rt_kprintf("[FP] Verify failed: %s\n", fp_get_error_msg(ret));
        }
    }
    else if (rt_strcmp(argv[1], "delete") == 0 && argc == 3)
    {
        rt_uint16_t id = atoi(argv[2]);
        rt_uint8_t ret = fp_delete_char(id, 1);
        rt_kprintf("[FP] Delete result: %s\n", fp_get_error_msg(ret));
    }
    else if (rt_strcmp(argv[1], "empty") == 0)
    {
        rt_uint8_t ret = fp_empty();
        rt_kprintf("[FP] Empty result: %s\n", fp_get_error_msg(ret));
    }
    else if (rt_strcmp(argv[1], "count") == 0)
    {
        rt_uint16_t count;
        rt_uint8_t ret = fp_get_valid_num(&count);
        if (ret == FP_OK)
        {
            rt_kprintf("[FP] Valid fingerprints: %d\n", count);
        }
        else
        {
            rt_kprintf("[FP] Get count failed: %s\n", fp_get_error_msg(ret));
        }
    }
    else
    {
        rt_kprintf("[FP] Invalid command. See 'fp_test'.\n");
    }
}
MSH_CMD_EXPORT(fp_test, Test AS608 fingerprint module);

#endif /* RT_USING_FINSH */
