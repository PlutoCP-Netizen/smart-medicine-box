/* filename: app_nfc.c */
/* 高频RFID读写器驱动 - 智能药箱项目 */

#include "bsp_system.h"
#include <string.h>

/*
 * =========================================================================
 *  硬件连接定义
 * =========================================================================
 *  - TX  -> PD8 (UART3_TX -> 模块RXD)
 *  - RX  -> PD9 (UART3_RX <- 模块TXD)
 *  - VIN -> 5V
 *  - GND -> GND
 * -------------------------------------------------------------------------
 */

/* 接收缓冲区 */
#define NFC_RX_BUF_SIZE      64
static rt_uint8_t nfc_rx_buf[NFC_RX_BUF_SIZE];
static rt_uint16_t nfc_rx_len = 0;

/* 串口设备 */
static rt_device_t nfc_uart_dev = RT_NULL;
static rt_sem_t nfc_rx_sem = RT_NULL;

/* ========== 内部函数 ========== */

/**
 * @brief 串口接收回调
 */
static rt_err_t nfc_uart_rx_callback(rt_device_t dev, rt_size_t size)
{
    rt_sem_release(nfc_rx_sem);
    return RT_EOK;
}

/**
 * @brief 计算校验值（异或取反）
 */
static rt_uint8_t nfc_calc_checksum(const rt_uint8_t *buf, rt_uint8_t len)
{
    rt_uint8_t checksum = 0;
    for (rt_uint8_t i = 0; i < len - 1; i++)
    {
        checksum ^= buf[i];
    }
    return ~checksum;
}

/**
 * @brief 验证接收数据的校验值
 */
static rt_bool_t nfc_verify_checksum(const rt_uint8_t *buf, rt_uint8_t len)
{
    rt_uint8_t calc_check = nfc_calc_checksum(buf, len);
    return (buf[len - 1] == calc_check) ? RT_TRUE : RT_FALSE;
}

/**
 * @brief 发送命令到NFC模块
 */
static void nfc_send_cmd(const rt_uint8_t *cmd, rt_uint8_t len)
{
    rt_device_write(nfc_uart_dev, 0, cmd, len);
}

/**
 * @brief 等待并接收应答包
 * @param timeout_ms 超时时间(毫秒)
 * @return 应答包数据指针，失败返回RT_NULL
 */
static rt_uint8_t *nfc_wait_response(rt_uint32_t timeout_ms)
{
    rt_uint32_t start_tick = rt_tick_get();
    rt_size_t read_len;

    nfc_rx_len = 0;
    rt_memset(nfc_rx_buf, 0, NFC_RX_BUF_SIZE);

    while ((rt_tick_get() - start_tick) < rt_tick_from_millisecond(timeout_ms))
    {
        /* 等待信号量，表示有数据到达 (100ms超时) */
        if (rt_sem_take(nfc_rx_sem, rt_tick_from_millisecond(100)) == RT_EOK)
        {
            /* 读取所有可用数据 */
            while ((read_len = rt_device_read(nfc_uart_dev, -1,
                   &nfc_rx_buf[nfc_rx_len], NFC_RX_BUF_SIZE - nfc_rx_len)) > 0)
            {
                nfc_rx_len += read_len;

                /* 检查是否收到足够的数据来解析包头 */
                if (nfc_rx_len >= 5)
                {
                    /* 验证包头和长度 */
                    if (nfc_rx_buf[0] == 0x02)
                    {
                        rt_uint8_t pkg_len = nfc_rx_buf[1];

                        /* 检查是否收到完整包 */
                        if (nfc_rx_len >= pkg_len)
                        {
                            return nfc_rx_buf;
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
 * @brief NFC模块初始化
 */
int nfc_init(void)
{
    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;

    /* 查找串口设备 */
    nfc_uart_dev = rt_device_find(NFC_UART_NAME);
    if (nfc_uart_dev == RT_NULL)
    {
        rt_kprintf("\n[NFC ERR] UART device '%s' not found!\n", NFC_UART_NAME);
        return -RT_ERROR;
    }

    /* 配置串口参数 */
    config.baud_rate = NFC_UART_BAUD;
    config.data_bits = DATA_BITS_8;
    config.stop_bits = STOP_BITS_1;
    config.parity = PARITY_NONE;
    rt_device_control(nfc_uart_dev, RT_DEVICE_CTRL_CONFIG, &config);

    /* 创建接收信号量 */
    nfc_rx_sem = rt_sem_create("nfc_rx", 0, RT_IPC_FLAG_FIFO);
    if (nfc_rx_sem == RT_NULL)
    {
        rt_kprintf("[NFC ERR] Semaphore creation failed!\n");
        return -RT_ERROR;
    }

    /* 打开串口设备 */
    if (rt_device_open(nfc_uart_dev, RT_DEVICE_FLAG_INT_RX) != RT_EOK)
    {
        rt_kprintf("[NFC ERR] Failed to open UART device!\n");
        return -RT_ERROR;
    }

    /* 设置接收回调 */
    rt_device_set_rx_indicate(nfc_uart_dev, nfc_uart_rx_callback);

    /* 打印初始化信息 */
    rt_kprintf("\n--- NFC RFID Reader Initialized ---\n");
    rt_kprintf(" > UART Device: %s (Baud: %d)\n", NFC_UART_NAME, NFC_UART_BAUD);
    rt_kprintf(" > Protocol   : High Frequency RFID (13.56MHz)\n");
    rt_kprintf("------------------------------------\n");

    return RT_EOK;
}
INIT_APP_EXPORT(nfc_init);

/**
 * @brief 读取卡号
 * @param card_id 存储卡号的缓冲区（6字节：2字节卡片类型+4字节卡号）
 * @return NFC_OK成功，其他失败
 */
rt_uint8_t nfc_read_id(rt_uint8_t *card_id)
{
    rt_uint8_t cmd[8];
    rt_uint8_t *response;

    /* 构造读卡号命令 */
    cmd[0] = 0x02;                  /* 包头 */
    cmd[1] = 0x08;                  /* 包长度 */
    cmd[2] = NFC_CMD_READ_ID;       /* 命令码 */
    cmd[3] = NFC_DEVICE_ADDR;       /* 设备地址 */
    cmd[4] = 0x00;                  /* 保留 */
    cmd[5] = 0x01;                  /* 蜂鸣器开启 */
    cmd[6] = 0x00;                  /* 保留 */
    cmd[7] = nfc_calc_checksum(cmd, 8);  /* 校验值 */

    /* 发送命令 */
    nfc_send_cmd(cmd, 8);

    /* 等待应答 */
    response = nfc_wait_response(500);
    if (response == RT_NULL)
    {
        return NFC_ERR_TIMEOUT;
    }

    /* 验证校验值 */
    if (!nfc_verify_checksum(response, response[1]))
    {
        return NFC_ERR;
    }

    /* 检查状态码 */
    if (response[4] != NFC_OK)
    {
        return response[4];
    }

    /* 验证包头和命令码 */
    if (response[0] == 0x02 && response[2] == NFC_CMD_READ_ID)
    {
        /* 复制卡号（6字节：2字节卡片类型+4字节卡号）*/
        rt_memcpy(card_id, &response[5], NFC_CARD_ID_SIZE);
        return NFC_OK;
    }

    return NFC_ERR;
}

/**
 * @brief 读取数据块
 * @param block 块号
 * @param data 存储数据的缓冲区（16字节）
 * @return NFC_OK成功，其他失败
 */
rt_uint8_t nfc_read_block(rt_uint8_t block, rt_uint8_t *data)
{
    rt_uint8_t cmd[8];
    rt_uint8_t *response;

    /* 构造读数据块命令 */
    cmd[0] = 0x02;                  /* 包头 */
    cmd[1] = 0x08;                  /* 包长度 */
    cmd[2] = NFC_CMD_READ_BLOCK;    /* 命令码 */
    cmd[3] = NFC_DEVICE_ADDR;       /* 设备地址 */
    cmd[4] = block;                 /* 块号 */
    cmd[5] = 0x01;                  /* 蜂鸣器开启 */
    cmd[6] = 0x00;                  /* 保留 */
    cmd[7] = nfc_calc_checksum(cmd, 8);  /* 校验值 */

    /* 发送命令 */
    nfc_send_cmd(cmd, 8);

    /* 等待应答 */
    response = nfc_wait_response(500);
    if (response == RT_NULL)
    {
        return NFC_ERR_TIMEOUT;
    }

    /* 验证校验值 */
    if (!nfc_verify_checksum(response, response[1]))
    {
        return NFC_ERR;
    }

    /* 检查状态码 */
    if (response[4] != NFC_OK)
    {
        return response[4];
    }

    /* 验证包头和命令码 */
    if (response[0] == 0x02 && response[2] == NFC_CMD_READ_BLOCK)
    {
        /* 复制数据（16字节）*/
        rt_memcpy(data, &response[5], NFC_BLOCK_SIZE);
        return NFC_OK;
    }

    return NFC_ERR;
}

/**
 * @brief 写入数据块
 * @param block 块号
 * @param data 要写入的数据（16字节）
 * @return NFC_OK成功，其他失败
 */
rt_uint8_t nfc_write_block(rt_uint8_t block, const rt_uint8_t *data)
{
    rt_uint8_t cmd[23];
    rt_uint8_t *response;

    /* 构造写数据块命令 */
    cmd[0] = 0x02;                  /* 包头 */
    cmd[1] = 0x17;                  /* 包长度 */
    cmd[2] = NFC_CMD_WRITE_BLOCK;   /* 命令码 */
    cmd[3] = NFC_DEVICE_ADDR;       /* 设备地址 */
    cmd[4] = block;                 /* 块号 */
    cmd[5] = 0x00;                  /* 蜂鸣器关闭 */

    /* 复制数据（16字节）*/
    rt_memcpy(&cmd[6], data, NFC_BLOCK_SIZE);

    /* 计算校验值 */
    cmd[22] = nfc_calc_checksum(cmd, 23);

    /* 发送命令 */
    nfc_send_cmd(cmd, 23);

    /* 等待应答 */
    response = nfc_wait_response(500);
    if (response == RT_NULL)
    {
        return NFC_ERR_TIMEOUT;
    }

    /* 验证校验值 */
    if (!nfc_verify_checksum(response, response[1]))
    {
        return NFC_ERR;
    }

    /* 检查状态码 */
    if (response[4] != NFC_OK)
    {
        return response[4];
    }

    /* 验证包头和命令码 */
    if (response[0] == 0x02 && response[2] == NFC_CMD_WRITE_BLOCK)
    {
        return NFC_OK;
    }

    return NFC_ERR;
}

/**
 * @brief 获取错误信息
 */
const char *nfc_get_error_msg(rt_uint8_t err_code)
{
    switch (err_code)
    {
    case NFC_OK:            return "OK";
    case NFC_ERR:           return "Operation failed";
    case NFC_ERR_TIMEOUT:   return "Communication timeout";
    default:                return "Unknown error";
    }
}

/* ========== Finsh测试命令 ========== */
/* 注意：nfc_test命令已移至user_auth_simple.c，此处已删除以避免重复定义 */

