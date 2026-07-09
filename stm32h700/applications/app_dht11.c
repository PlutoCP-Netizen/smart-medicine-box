/* filename: app_dht11.c */

#include "app_dht11.h"

/* DWT (Data Watchpoint and Trace) 寄存器定义 */
#define DWT_CTRL    (*(volatile uint32_t *)0xE0001000)
#define DWT_CYCCNT  (*(volatile uint32_t *)0xE0001004)
#define DEM_CR      (*(volatile uint32_t *)0xE000EDFC)

#define DEM_CR_TRCENA   (1 << 24)
#define DWT_CTRL_CYCCNTENA  (1 << 0)

/* 系统时钟频率 (120MHz) - 修正: 与实际SystemClock_Config一致 */
#define SYSTEM_CLOCK_MHZ    120

/* 超时计数 (增加余量) */
#define DHT11_TIMEOUT_US    120

/* 静态变量 */
static uint8_t dht11_initialized = 0;

/* 语音播报 - 使用UART6 */
static rt_device_t asr_uart = RT_NULL;
#define DHT11_TEMP_HIGH_THRESHOLD       25
#define DHT11_TEMP_LOW_THRESHOLD        18
#define DHT11_HUMIDITY_HIGH_THRESHOLD   60
#define DHT11_HUMIDITY_LOW_THRESHOLD    40
static rt_tick_t last_temp_high_alert = 0;
static rt_tick_t last_temp_low_alert = 0;
static rt_tick_t last_humi_high_alert = 0;
static rt_tick_t last_humi_low_alert = 0;
#define DHT11_ALERT_INTERVAL_MS         10000
static rt_thread_t dht11_monitor_thread = RT_NULL;

/* 函数前置声明 */
static void dht11_monitor_thread_entry(void *parameter);

/**
 * @brief 初始化DWT计数器 (用于微秒级精确延时)
 *
 * DWT是Cortex-M7内核自带的调试单元，提供32位自由运行计数器
 * 计数频率 = CPU频率 (180MHz)，精度约5.6ns
 */
static void dwt_delay_init(void)
{
    /* 使能DWT */
    DEM_CR |= DEM_CR_TRCENA;

    /* 复位计数器 */
    DWT_CYCCNT = 0;

    /* 启动计数器 */
    DWT_CTRL |= DWT_CTRL_CYCCNTENA;
}

/**
 * @brief 微秒级精确延时 (修复版本 - 动态获取系统时钟)
 *
 * @param us 延时时间 (微秒)
 *
 * @note 基于DWT硬件计数器，不受中断影响，精度±1个CPU周期
 * @note 自动适配系统时钟频率，无需手动修改宏定义
 */
static inline void delay_us(uint32_t us)
{
    uint32_t start = DWT_CYCCNT;

    /* 动态获取系统时钟频率 (Hz)，转换为MHz
     * SystemCoreClock 是RT-Thread提供的全局变量，自动更新
     * 例如: 120MHz → 120 cycles/us
     *       180MHz → 180 cycles/us
     */
    uint32_t clock_mhz = SystemCoreClock / 1000000;
    uint32_t cycles = us * clock_mhz;

    while ((DWT_CYCCNT - start) < cycles);
}

/**
 * @brief 设置GPIO为输出模式
 */
static inline void dht11_gpio_output(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DHT11_GPIO_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;     // 推挽输出（关键修改）
    GPIO_InitStruct.Pull = GPIO_NOPULL;             // 推挽模式不需要上拉
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStruct);
}

/**
 * @brief 设置GPIO为输入模式
 */
static inline void dht11_gpio_input(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DHT11_GPIO_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;         // 输入模式
    GPIO_InitStruct.Pull = GPIO_PULLUP;             // 输入时启用上拉
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStruct);
}

/**
 * @brief 复位DHT11传感器
 *
 * 主机拉低数据线至少18ms，然后释放总线，等待DHT11响应
 *
 * 关键修改：拉低后立即切换到输入模式，让DHT11能够控制总线
 */
static void dht11_reset(void)
{
    /* 步骤1: 切换到推挽输出模式 */
    dht11_gpio_output();

    /* 步骤2: 拉低数据线18ms以上 (增加余量确保可靠复位) */
    DHT11_DQ_OUT_LOW();
    delay_us(22000);        // 延时22ms (DHT11要求≥18ms，增加余量)

    /* 步骤3: 立即切换到输入模式（带上拉）
     * 关键：不要在推挽输出模式下拉高，而是切换到输入模式
     * 输入模式的上拉电阻会自动拉高数据线
     * 这样DHT11就可以拉低数据线发送响应信号了
     */
    dht11_gpio_input();

    /* 步骤4: 等待20-40us让数据线稳定 */
    delay_us(30);

    /* 现在DHT11可以拉低数据线发送响应信号了 */
}

/**
 * @brief 等待DHT11响应
 *
 * @return DHT11_OK-成功, DHT11_ERR_NO_RESPONSE-无响应
 *
 * DHT11响应时序:
 *   1. 拉低数据线80us
 *   2. 拉高数据线80us
 */
static uint8_t dht11_check(void)
{
    uint8_t timeout = 0;

    /* 等待DHT11拉低数据线 (响应信号) */
    while (DHT11_DQ_IN() && timeout < DHT11_TIMEOUT_US)
    {
        timeout++;
        delay_us(1);
    }
    if (timeout >= DHT11_TIMEOUT_US)
        return DHT11_ERR_NO_RESPONSE;

    timeout = 0;

    /* 等待DHT11拉高数据线 */
    while (!DHT11_DQ_IN() && timeout < DHT11_TIMEOUT_US)
    {
        timeout++;
        delay_us(1);
    }
    if (timeout >= DHT11_TIMEOUT_US)
        return DHT11_ERR_NO_RESPONSE;

    /* 关键修复：等待DHT11的响应高电平结束
     * DHT11响应高电平持续80us，必须等待其结束后才能开始读数据
     */
    timeout = 0;
    while (DHT11_DQ_IN() && timeout < DHT11_TIMEOUT_US)
    {
        timeout++;
        delay_us(1);
    }
    if (timeout >= DHT11_TIMEOUT_US)
        return DHT11_ERR_NO_RESPONSE;

    return DHT11_OK;
}

/**
 * @brief 从DHT11读取一个位 (修复版本 - 测量高电平持续时间)
 *
 * @return 0 或 1
 *
 * DHT11数据位时序:
 *   - 每个位以50us低电平开始
 *   - 数据'0': 26-28us高电平
 *   - 数据'1': 70us高电平
 *
 * 修复说明:
 *   - 改为测量高电平持续时间，而非固定延时采样
 *   - 使用40us作为判断阈值 (在'0'的28us和'1'的70us之间)
 *   - 增强超时保护机制
 */
static uint8_t dht11_read_bit(void)
{
    uint8_t timeout = 0;
    uint8_t high_time = 0;

    /* 等待50us低电平结束 */
    while (!DHT11_DQ_IN() && timeout < DHT11_TIMEOUT_US)
    {
        timeout++;
        delay_us(1);
    }

    /* 超时检测 */
    if (timeout >= DHT11_TIMEOUT_US)
    {
        return 0;  // 超时，返回0
    }

    /* 关键修复: 测量高电平持续时间 */
    timeout = 0;
    while (DHT11_DQ_IN() && timeout < DHT11_TIMEOUT_US)
    {
        timeout++;
        high_time++;
        delay_us(1);
    }

    /* 根据高电平持续时间判断数据位
     * 注意: 由于测量循环的额外开销，测量值会偏小
     * 实际观测: 数据'0'约15us，数据'1'约45us
     * 阈值设为40us (调整后的保守值，在15us和45us之间)
     */
    if (high_time > 40)
    {
        return 1;  // 高电平>40us → 数据'1'
    }
    else
    {
        return 0;  // 高电平<40us → 数据'0'
    }
}

/**
 * @brief 从DHT11读取一个字节
 *
 * @return 读取的字节数据
 *
 * DHT11数据格式: 高位在前 (MSB first)
 */
static uint8_t dht11_read_byte(void)
{
    uint8_t data = 0;

    for (int i = 0; i < 8; i++)
    {
        data <<= 1;
        data |= dht11_read_bit();
    }

    return data;
}

/**
 * @brief 初始化DHT11传感器
 */
void dht11_init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* 使能GPIOA时钟 */
    DHT11_GPIO_CLK_ENABLE();

    /* 初始化DWT延时计数器 */
    dwt_delay_init();

    /* 配置GPIO为推挽输出（关键修改：从开漏改为推挽）*/
    GPIO_InitStruct.Pin = DHT11_GPIO_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;     // 推挽输出（可以主动输出高电平）
    GPIO_InitStruct.Pull = GPIO_NOPULL;             // 推挽模式不需要上拉
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;   // 高速
    HAL_GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStruct);

    /* 默认拉高数据线 */
    DHT11_DQ_OUT_HIGH();

    dht11_initialized = 1;

    rt_kprintf("[DHT11] Initialized on PB0\n");

    /* 打开UART6用于语音播报 */
    asr_uart = rt_device_find("uart6");
    if (asr_uart != RT_NULL)
    {
        rt_device_open(asr_uart, RT_DEVICE_FLAG_RDWR);
        rt_kprintf("[DHT11] ASR UART6 opened\n");
    }

    /* 创建监控线程 */
    dht11_monitor_thread = rt_thread_create("dht11_mon",
                                            dht11_monitor_thread_entry,
                                            RT_NULL,
                                            1024,
                                            18,
                                            20);

    if (dht11_monitor_thread != RT_NULL)
    {
        rt_thread_startup(dht11_monitor_thread);
        rt_kprintf("[DHT11] Monitor thread started\n");
    }
}

/**
 * @brief 读取DHT11温湿度数据
 *
 * @param temp 温度值指针 (单位: °C)
 * @param humi 湿度值指针 (单位: %RH)
 * @return DHT11_OK-成功, 其他-错误码
 *
 * DHT11数据格式 (40位):
 *   [湿度整数][湿度小数][温度整数][温度小数][校验和]
 *   校验和 = 湿度整数 + 湿度小数 + 温度整数 + 温度小数
 */
uint8_t dht11_read_data(uint8_t *temp, uint8_t *humi)
{
    uint8_t buf[5];
    uint8_t checksum;
    rt_base_t level;

    if (!dht11_initialized)
    {
        rt_kprintf("[DHT11 ERR] Not initialized!\n");
        return DHT11_ERR_NO_RESPONSE;
    }

    /* 关闭中断 (保证时序准确性，关键区域约5ms) */
    level = rt_hw_interrupt_disable();

    /* 复位DHT11 */
    dht11_reset();

    /* 检查DHT11响应 */
    if (dht11_check() != DHT11_OK)
    {
        rt_hw_interrupt_enable(level);
        return DHT11_ERR_NO_RESPONSE;
    }

    /* 读取40位数据 (5个字节) */
    for (int i = 0; i < 5; i++)
    {
        buf[i] = dht11_read_byte();
    }

    /* 恢复中断 */
    rt_hw_interrupt_enable(level);

    /* 校验数据 */
    checksum = buf[0] + buf[1] + buf[2] + buf[3];
    if (checksum != buf[4])
    {
        rt_kprintf("[DHT11 ERR] Checksum error! Calc: 0x%02X, Recv: 0x%02X\n",
                   checksum, buf[4]);
        return DHT11_ERR_CHECKSUM;
    }

    /* 数据范围检查 (根据DHT11规格书) */
    if (buf[0] > 100)  // 湿度不应超过100%
    {
        rt_kprintf("[DHT11 ERR] Humidity out of range: %d%%RH (max 100%%)\n", buf[0]);
        rt_kprintf("[DHT11 ERR] Sensor may be damaged or pin conflict!\n");
        return DHT11_ERR_CHECKSUM;
    }

    if (buf[1] != 0)  // DHT11湿度小数部分应为0
    {
        rt_kprintf("[DHT11 WARN] Humidity decimal should be 0, got: %d\n", buf[1]);
    }

    if (buf[3] != 0)  // DHT11温度小数部分应为0
    {
        rt_kprintf("[DHT11 WARN] Temperature decimal should be 0, got: %d\n", buf[3]);
    }

    /* 提取温湿度数据 */
    *humi = buf[0];  // 湿度整数部分 (DHT11小数部分为0)
    *temp = buf[2];  // 温度整数部分 (DHT11小数部分为0)

    return DHT11_OK;
}

/**
 * @brief 获取错误描述字符串
 *
 * @param err_code 错误码
 * @return 错误描述字符串
 */
const char* dht11_get_error_string(uint8_t err_code)
{
    switch (err_code)
    {
        case DHT11_OK:
            return "Success";
        case DHT11_ERR_TIMEOUT:
            return "Timeout";
        case DHT11_ERR_CHECKSUM:
            return "Checksum error";
        case DHT11_ERR_NO_RESPONSE:
            return "No response from sensor";
        default:
            return "Unknown error";
    }
}

static void dht11_check_and_alert(uint8_t temp, uint8_t humi)
{
    rt_tick_t current_tick = rt_tick_get();

    if (asr_uart == RT_NULL)
        return;

    if (temp > DHT11_TEMP_HIGH_THRESHOLD)
    {
        if ((current_tick - last_temp_high_alert) > rt_tick_from_millisecond(DHT11_ALERT_INTERVAL_MS))
        {
            rt_device_write(asr_uart, 0, "collision", 9);
            last_temp_high_alert = current_tick;
        }
    }
    else if (temp < DHT11_TEMP_LOW_THRESHOLD)
    {
        if ((current_tick - last_temp_low_alert) > rt_tick_from_millisecond(DHT11_ALERT_INTERVAL_MS))
        {
            rt_device_write(asr_uart, 0, "collision", 9);
            last_temp_low_alert = current_tick;
        }
    }

    if (humi > DHT11_HUMIDITY_HIGH_THRESHOLD)
    {
        if ((current_tick - last_humi_high_alert) > rt_tick_from_millisecond(DHT11_ALERT_INTERVAL_MS))
        {
            rt_device_write(asr_uart, 0, "wear", 4);
            last_humi_high_alert = current_tick;
        }
    }
    else if (humi < DHT11_HUMIDITY_LOW_THRESHOLD)
    {
        if ((current_tick - last_humi_low_alert) > rt_tick_from_millisecond(DHT11_ALERT_INTERVAL_MS))
        {
            rt_device_write(asr_uart, 0, "wear", 4);
            last_humi_low_alert = current_tick;
        }
    }
}

/**
 * @brief DHT11监控线程入口
 */
static void dht11_monitor_thread_entry(void *parameter)
{
    uint8_t temperature, humidity;
    uint8_t ret;

    rt_kprintf("[DHT11] Monitor thread started\n");

    /* 等待传感器稳定 */
    rt_thread_mdelay(2000);

    while (1)
    {
        /* 读取温湿度 */
        ret = dht11_read_data(&temperature, &humidity);

        if (ret == DHT11_OK)
        {
            /* 检测异常并语音播报 */
            dht11_check_and_alert(temperature, humidity);
        }

        /* 每5秒检测一次 */
        rt_thread_mdelay(5000);
    }
}

/* 主命令: 读取并显示DHT11温湿度 (用户要求的简洁命令) */
static int dht11(int argc, char *argv[])
{
    uint8_t temperature, humidity;
    uint8_t ret;

    ret = dht11_read_data(&temperature, &humidity);

    if (ret == DHT11_OK)
    {
        rt_kprintf("[DHT11] Temperature: %dC, Humidity: %d%%RH\n",
                   temperature, humidity);
    }
    else
    {
        rt_kprintf("[DHT11 ERR] Read failed: %s\n",
                   dht11_get_error_string(ret));
    }

    return 0;
}
MSH_CMD_EXPORT(dht11, Read DHT11 temperature and humidity);

/* 调试命令: 详细测试 */
static int dht11_test(int argc, char *argv[])
{
    uint8_t temperature, humidity;
    uint8_t ret;

    rt_kprintf("\n[DHT11 Test] Reading sensor...\n");
    rt_kprintf("[DHT11 Test] System Clock: %lu Hz (%lu MHz)\n",
               SystemCoreClock, SystemCoreClock / 1000000);
    rt_kprintf("[DHT11 Test] DWT CYCCNT: 0x%08lX\n", DWT_CYCCNT);

    ret = dht11_read_data(&temperature, &humidity);

    if (ret == DHT11_OK)
    {
        rt_kprintf("[DHT11] Temperature: %dC, Humidity: %d%%RH\n",
                   temperature, humidity);
    }
    else
    {
        rt_kprintf("[DHT11 ERR] Read failed: %s\n",
                   dht11_get_error_string(ret));
    }

    return 0;
}
MSH_CMD_EXPORT(dht11_test, Test DHT11 sensor with details);

/* 调试命令：读取原始数据 (增强版，包含数据验证) */
static int dht11_raw(int argc, char *argv[])
{
    uint8_t buf[5];
    rt_base_t level;
    uint8_t checksum;

    rt_kprintf("\n[DHT11 RAW] Reading raw data...\n");

    /* 关闭中断 */
    level = rt_hw_interrupt_disable();

    /* 复位DHT11 */
    dht11_reset();

    /* 检查DHT11响应 */
    if (dht11_check() != DHT11_OK)
    {
        rt_hw_interrupt_enable(level);
        rt_kprintf("[DHT11 RAW] No response from sensor!\n");
        return -1;
    }

    /* 读取40位数据 */
    for (int i = 0; i < 5; i++)
    {
        buf[i] = dht11_read_byte();
    }

    /* 恢复中断 */
    rt_hw_interrupt_enable(level);

    /* 显示原始数据 */
    rt_kprintf("[DHT11 RAW] Data: 0x%02X 0x%02X 0x%02X 0x%02X 0x%02X\n",
               buf[0], buf[1], buf[2], buf[3], buf[4]);

    checksum = buf[0] + buf[1] + buf[2] + buf[3];
    rt_kprintf("[DHT11 RAW] Checksum: Calc=0x%02X, Recv=0x%02X, %s\n",
               checksum, buf[4], (checksum == buf[4]) ? "OK" : "ERROR");

    rt_kprintf("[DHT11 RAW] Humidity: %d.%d %%RH\n", buf[0], buf[1]);
    rt_kprintf("[DHT11 RAW] Temperature: %d.%d C\n", buf[2], buf[3]);

    /* 数据合理性检查 (根据DHT11规格书) */
    rt_kprintf("\n[DHT11 RAW] Data Validation:\n");

    if (buf[0] > 100)
    {
        rt_kprintf("  ERROR: Humidity %d%%RH exceeds 100%% (INVALID!)\n", buf[0]);
        rt_kprintf("  -> Possible causes: Sensor damaged, pin conflict, or wrong sensor type\n");
    }
    else if (buf[0] < 20 || buf[0] > 90)
    {
        rt_kprintf("  Warning: Humidity %d%%RH outside typical range (20-90%%RH)\n", buf[0]);
    }
    else
    {
        rt_kprintf("  OK: Humidity %d%%RH is valid\n", buf[0]);
    }

    if (buf[1] != 0)
    {
        rt_kprintf("  Warning: Humidity decimal %d should be 0 for DHT11\n", buf[1]);
        rt_kprintf("  -> You may have a DHT22 sensor instead of DHT11\n");
    }
    else
    {
        rt_kprintf("  OK: Humidity decimal is 0 (correct for DHT11)\n");
    }

    if (buf[2] > 50)
    {
        rt_kprintf("  Warning: Temperature %dC exceeds typical range (0-50C)\n", buf[2]);
    }
    else
    {
        rt_kprintf("  OK: Temperature %dC is valid\n", buf[2]);
    }

    if (buf[3] != 0)
    {
        rt_kprintf("  Warning: Temperature decimal %d should be 0 for DHT11\n", buf[3]);
        rt_kprintf("  -> You may have a DHT22 sensor instead of DHT11\n");
    }
    else
    {
        rt_kprintf("  OK: Temperature decimal is 0 (correct for DHT11)\n");
    }

    return 0;
}
MSH_CMD_EXPORT(dht11_raw, Read DHT11 raw data with validation);

/* 调试命令：测量高电平时间（用于验证修复效果） */
static int dht11_timing(int argc, char *argv[])
{
    uint8_t buf[5];
    uint8_t high_times[40];  // 记录40个数据位的高电平时间
    rt_base_t level;
    uint8_t checksum;
    int bit_index = 0;

    rt_kprintf("\n[DHT11 TIMING] Measuring high-level duration for each bit...\n");

    /* 关闭中断 */
    level = rt_hw_interrupt_disable();

    /* 复位DHT11 */
    dht11_reset();

    /* 检查DHT11响应 */
    if (dht11_check() != DHT11_OK)
    {
        rt_hw_interrupt_enable(level);
        rt_kprintf("[DHT11 TIMING] No response from sensor!\n");
        return -1;
    }

    /* 读取40位数据并记录高电平时间 */
    for (int i = 0; i < 5; i++)
    {
        uint8_t byte = 0;
        for (int j = 0; j < 8; j++)
        {
            uint8_t timeout = 0;
            uint8_t high_time = 0;

            /* 等待低电平结束 */
            while (!DHT11_DQ_IN() && timeout < DHT11_TIMEOUT_US)
            {
                timeout++;
                delay_us(1);
            }

            /* 测量高电平持续时间 */
            timeout = 0;
            while (DHT11_DQ_IN() && timeout < DHT11_TIMEOUT_US)
            {
                timeout++;
                high_time++;
                delay_us(1);
            }

            high_times[bit_index++] = high_time;

            /* 构建字节数据 */
            byte <<= 1;
            if (high_time > 40)
            {
                byte |= 1;
            }
        }
        buf[i] = byte;
    }

    /* 恢复中断 */
    rt_hw_interrupt_enable(level);

    /* 显示原始数据 */
    rt_kprintf("[DHT11 TIMING] Data: 0x%02X 0x%02X 0x%02X 0x%02X 0x%02X\n",
               buf[0], buf[1], buf[2], buf[3], buf[4]);

    checksum = buf[0] + buf[1] + buf[2] + buf[3];
    rt_kprintf("[DHT11 TIMING] Checksum: Calc=0x%02X, Recv=0x%02X, %s\n",
               checksum, buf[4], (checksum == buf[4]) ? "OK" : "ERROR");

    rt_kprintf("[DHT11 TIMING] Humidity: %d.%d %%RH\n", buf[0], buf[1]);
    rt_kprintf("[DHT11 TIMING] Temperature: %d.%d C\n", buf[2], buf[3]);

    /* 显示每个字节的高电平时间 */
    rt_kprintf("\n[DHT11 TIMING] High-level duration for each bit (us):\n");
    for (int i = 0; i < 5; i++)
    {
        rt_kprintf("  Byte %d (0x%02X): ", i, buf[i]);
        for (int j = 0; j < 8; j++)
        {
            rt_kprintf("%2d ", high_times[i * 8 + j]);
        }
        rt_kprintf("\n");
    }

    /* 统计高电平时间分布 */
    int count_0 = 0, count_1 = 0;
    uint32_t sum_0 = 0, sum_1 = 0;
    uint8_t min_0 = 255, max_0 = 0;
    uint8_t min_1 = 255, max_1 = 0;

    for (int i = 0; i < 40; i++)
    {
        if (high_times[i] <= 40)
        {
            count_0++;
            sum_0 += high_times[i];
            if (high_times[i] < min_0) min_0 = high_times[i];
            if (high_times[i] > max_0) max_0 = high_times[i];
        }
        else
        {
            count_1++;
            sum_1 += high_times[i];
            if (high_times[i] < min_1) min_1 = high_times[i];
            if (high_times[i] > max_1) max_1 = high_times[i];
        }
    }

    rt_kprintf("\n[DHT11 TIMING] Statistics:\n");
    rt_kprintf("  Bit '0' count: %d, avg: %d us, range: %d-%d us\n",
               count_0, count_0 > 0 ? sum_0/count_0 : 0, min_0, max_0);
    rt_kprintf("  Bit '1' count: %d, avg: %d us, range: %d-%d us\n",
               count_1, count_1 > 0 ? sum_1/count_1 : 0, min_1, max_1);
    rt_kprintf("  Threshold: 40 us (adjusted for 120MHz)\n");
    rt_kprintf("  Expected: Bit '0' ~15us, Bit '1' ~45us (measured values)\n");

    return 0;
}
MSH_CMD_EXPORT(dht11_timing, Measure DHT11 bit timing);
