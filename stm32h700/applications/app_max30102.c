/* filename: app_max30102.c */
/* MAX30102 Heart Rate & SpO2 Sensor Driver - Smart Medicine Box Project */

#include "bsp_system.h"
#include <rtdevice.h>
#include <string.h>

/* ========== Hardware Configuration ========== */
static struct rt_i2c_bus_device *i2c_bus = RT_NULL;
static rt_sem_t max30102_sem = RT_NULL;
static rt_thread_t max30102_thread = RT_NULL;

/* ========== Data Buffers ========== */
static rt_uint32_t ir_buffer[MAX30102_BUFFER_SIZE];
static rt_uint32_t red_buffer[MAX30102_BUFFER_SIZE];
static rt_uint16_t buffer_index = 0;
static max30102_data_t latest_data = {0};
static rt_bool_t measurement_active = RT_FALSE;
static rt_uint32_t interrupt_count = 0;  /* Debug: interrupt counter */

/* ========== 语音播报 - 使用UART6 ========== */
static rt_device_t asr_uart = RT_NULL;
#define MAX30102_HR_HIGH_THRESHOLD      90
#define MAX30102_HR_LOW_THRESHOLD       65
#define MAX30102_SPO2_LOW_THRESHOLD     97
static rt_tick_t last_hr_high_alert = 0;
static rt_tick_t last_hr_low_alert = 0;
static rt_tick_t last_spo2_low_alert = 0;
#define ALERT_INTERVAL_MS               10000

/* ========== I2C Communication Layer ========== */

/**
 * @brief Write a register
 */
static rt_err_t max30102_write_reg(rt_uint8_t reg, rt_uint8_t value)
{
    struct rt_i2c_msg msgs;
    rt_uint8_t buf[2];

    buf[0] = reg;
    buf[1] = value;

    msgs.addr  = MAX30102_I2C_ADDR;
    msgs.flags = RT_I2C_WR;
    msgs.buf   = buf;
    msgs.len   = 2;

    if (rt_i2c_transfer(i2c_bus, &msgs, 1) == 1)
        return RT_EOK;
    else
        return -RT_ERROR;
}

/**
 * @brief Read a register
 */
static rt_err_t max30102_read_reg(rt_uint8_t reg, rt_uint8_t *value)
{
    struct rt_i2c_msg msgs[2];

    msgs[0].addr  = MAX30102_I2C_ADDR;
    msgs[0].flags = RT_I2C_WR;
    msgs[0].buf   = &reg;
    msgs[0].len   = 1;

    msgs[1].addr  = MAX30102_I2C_ADDR;
    msgs[1].flags = RT_I2C_RD;
    msgs[1].buf   = value;
    msgs[1].len   = 1;

    if (rt_i2c_transfer(i2c_bus, msgs, 2) == 2)
        return RT_EOK;
    else
        return -RT_ERROR;
}

/**
 * @brief Read FIFO data
 */
rt_err_t max30102_read_fifo(rt_uint32_t *red_led, rt_uint32_t *ir_led)
{
    rt_uint8_t fifo_data[6];
    struct rt_i2c_msg msgs[2];
    rt_uint8_t reg = MAX30102_REG_FIFO_DATA;

    msgs[0].addr  = MAX30102_I2C_ADDR;
    msgs[0].flags = RT_I2C_WR;
    msgs[0].buf   = &reg;
    msgs[0].len   = 1;

    msgs[1].addr  = MAX30102_I2C_ADDR;
    msgs[1].flags = RT_I2C_RD;
    msgs[1].buf   = fifo_data;
    msgs[1].len   = 6;

    if (rt_i2c_transfer(i2c_bus, msgs, 2) != 2)
        return -RT_ERROR;

    /* Parse RED LED data (18-bit) */
    *red_led = ((rt_uint32_t)fifo_data[0] << 16) |
               ((rt_uint32_t)fifo_data[1] << 8) |
               fifo_data[2];
    *red_led &= 0x3FFFF;  /* Mask to 18 bits */

    /* Parse IR LED data (18-bit) */
    *ir_led = ((rt_uint32_t)fifo_data[3] << 16) |
              ((rt_uint32_t)fifo_data[4] << 8) |
              fifo_data[5];
    *ir_led &= 0x3FFFF;  /* Mask to 18 bits */

    return RT_EOK;
}

/* ========== Hardware Control ========== */

/**
 * @brief Reset MAX30102
 */
rt_err_t max30102_reset(void)
{
    rt_err_t ret;

    /* Write reset bit */
    ret = max30102_write_reg(MAX30102_REG_MODE_CONFIG, 0x40);
    if (ret != RT_EOK)
        return ret;

    /* Wait for reset to complete */
    rt_thread_mdelay(100);

    return RT_EOK;
}

/**
 * @brief Check finger detection
 */
rt_bool_t max30102_check_finger(void)
{
    rt_uint32_t red_led, ir_led;

    if (max30102_read_fifo(&red_led, &ir_led) != RT_EOK)
        return RT_FALSE;

    /* Check if IR signal is above threshold */
    return (ir_led > MAX30102_FINGER_THRESHOLD) ? RT_TRUE : RT_FALSE;
}

/**
 * @brief Start measurement
 */
rt_err_t max30102_start_measurement(void)
{
    measurement_active = RT_TRUE;
    buffer_index = 0;
    rt_memset(ir_buffer, 0, sizeof(ir_buffer));
    rt_memset(red_buffer, 0, sizeof(red_buffer));

    rt_kprintf("[MAX30102] Measurement started\n");
    return RT_EOK;
}

/**
 * @brief Stop measurement
 */
rt_err_t max30102_stop_measurement(void)
{
    measurement_active = RT_FALSE;
    rt_kprintf("[MAX30102] Measurement stopped\n");
    return RT_EOK;
}

/* ========== Algorithm Processing ========== */

/**
 * @brief Calculate heart rate and SpO2 (Optimized)
 */
void max30102_calculate_hr_spo2(rt_uint32_t *ir_buf, rt_uint32_t *red_buf,
                                 rt_int32_t buf_len, max30102_data_t *result)
{
    rt_int32_t i;
    rt_int32_t ir_mean, red_mean;
    rt_int32_t ir_ac, red_ac;
    rt_int32_t peaks[20];
    rt_int32_t peak_count = 0;
    rt_int32_t threshold;
    rt_int32_t last_peak = -60;  /* Minimum 60 samples = 0.6s = 100 bpm max */

    /* Calculate DC component (mean) */
    ir_mean = 0;
    red_mean = 0;
    for (i = 0; i < buf_len; i++)
    {
        ir_mean += ir_buf[i];
        red_mean += red_buf[i];
    }
    ir_mean /= buf_len;
    red_mean /= buf_len;

    /* Calculate AC component (peak-to-peak) */
    ir_ac = 0;
    red_ac = 0;
    for (i = 0; i < buf_len; i++)
    {
        rt_int32_t ir_diff = ir_buf[i] - ir_mean;
        rt_int32_t red_diff = red_buf[i] - red_mean;
        if (ir_diff > ir_ac) ir_ac = ir_diff;
        if (red_diff > red_ac) red_ac = red_diff;
    }

    /* Improved peak detection with adaptive threshold */
    threshold = ir_mean + (ir_ac * 3 / 5);  /* 60% of AC amplitude */

    for (i = 2; i < buf_len - 2; i++)
    {
        /* Check if current point is a local maximum */
        if (ir_buf[i] > threshold &&
            ir_buf[i] > ir_buf[i-1] && ir_buf[i] > ir_buf[i-2] &&
            ir_buf[i] > ir_buf[i+1] && ir_buf[i] > ir_buf[i+2] &&
            (i - last_peak) > 60)  /* Minimum 60 samples = 100 bpm max */
        {
            if (peak_count < 20)
            {
                peaks[peak_count++] = i;
                last_peak = i;
            }
        }
    }

    /* Calculate heart rate from peaks with improved validation */
    if (peak_count >= 3)  /* Require at least 3 peaks for reliability */
    {
        rt_int32_t interval_sum = 0;
        rt_int32_t interval_min = 999999;
        rt_int32_t interval_max = 0;

        /* Calculate intervals and find min/max */
        for (i = 1; i < peak_count; i++)
        {
            rt_int32_t interval = peaks[i] - peaks[i-1];
            interval_sum += interval;
            if (interval < interval_min) interval_min = interval;
            if (interval > interval_max) interval_max = interval;
        }

        /* Check interval consistency (reject if variation > 50%) */
        if (interval_max > interval_min * 3 / 2)
        {
            result->valid = RT_FALSE;
            return;
        }

        rt_int32_t avg_interval = interval_sum / (peak_count - 1);
        result->heart_rate = (MAX30102_SAMPLE_RATE * 60) / avg_interval;

        /* Validate heart rate range */
        if (result->heart_rate < 40 || result->heart_rate > 120)
        {
            result->valid = RT_FALSE;
            return;
        }
    }
    else
    {
        result->valid = RT_FALSE;
        return;
    }

    /* Calculate SpO2 using R ratio */
    if (red_ac > 0 && ir_ac > 0 && red_mean > 0 && ir_mean > 0)
    {
        /* R = (AC_red / DC_red) / (AC_ir / DC_ir) */
        rt_int32_t ratio = (red_ac * ir_mean * 100) / (red_mean * ir_ac);

        /* SpO2 = 110 - 25 * R (simplified formula) */
        result->spo2 = 110 - (ratio / 4);

        /* Clamp SpO2 to valid range */
        if (result->spo2 < 70) result->spo2 = 70;
        if (result->spo2 > 100) result->spo2 = 100;

        result->valid = RT_TRUE;
    }
    else
    {
        result->valid = RT_FALSE;
    }
}

static void max30102_check_and_alert(max30102_data_t *data)
{
    rt_tick_t current_tick = rt_tick_get();

    if (!data->valid || !data->finger_detected || asr_uart == RT_NULL)
        return;

    if (data->heart_rate > MAX30102_HR_HIGH_THRESHOLD)
    {
        if ((current_tick - last_hr_high_alert) > rt_tick_from_millisecond(ALERT_INTERVAL_MS))
        {
            rt_device_write(asr_uart, 0, "heartrate", 9);
            last_hr_high_alert = current_tick;
        }
    }
    else if (data->heart_rate < MAX30102_HR_LOW_THRESHOLD)
    {
        if ((current_tick - last_hr_low_alert) > rt_tick_from_millisecond(ALERT_INTERVAL_MS))
        {
            rt_device_write(asr_uart, 0, "heartrate", 9);
            last_hr_low_alert = current_tick;
        }
    }

    if (data->spo2 < MAX30102_SPO2_LOW_THRESHOLD)
    {
        if ((current_tick - last_spo2_low_alert) > rt_tick_from_millisecond(ALERT_INTERVAL_MS))
        {
            rt_device_write(asr_uart, 0, "spo2", 4);
            last_spo2_low_alert = current_tick;
        }
    }
}

/* ========== Interrupt Handler ========== */

/**
 * @brief INT pin interrupt callback
 */
static void max30102_int_callback(void *args)
{
    /* Debug: increment interrupt counter */
    interrupt_count++;

    /* Release semaphore to notify data thread */
    rt_sem_release(max30102_sem);
}

/* ========== Data Acquisition Thread ========== */

/**
 * @brief Data acquisition thread
 */
static void max30102_thread_entry(void *parameter)
{
    rt_uint32_t red_led, ir_led;
    rt_bool_t finger_was_detected = RT_FALSE;

    rt_kprintf("[MAX30102] Data acquisition thread started\n");

    while (1)
    {
        /* Wait for interrupt signal */
        if (rt_sem_take(max30102_sem, rt_tick_from_millisecond(200)) != RT_EOK)
            continue;

        /* Read FIFO data */
        if (max30102_read_fifo(&red_led, &ir_led) != RT_EOK)
            continue;

        /* Check finger detection */
        rt_bool_t finger_detected = (ir_led > MAX30102_FINGER_THRESHOLD);

        if (finger_detected && !finger_was_detected)
        {
            /* Finger just placed */
            rt_kprintf("[MAX30102] Finger detected, starting measurement...\n");
            max30102_start_measurement();
            finger_was_detected = RT_TRUE;
        }
        else if (!finger_detected && finger_was_detected)
        {
            /* Finger removed */
            rt_kprintf("[MAX30102] Finger removed\n");
            max30102_stop_measurement();
            finger_was_detected = RT_FALSE;
            continue;
        }

        /* Store data if measurement is active */
        if (measurement_active && finger_detected)
        {
            ir_buffer[buffer_index] = ir_led;
            red_buffer[buffer_index] = red_led;
            buffer_index++;

            /* Calculate when buffer is full */
            if (buffer_index >= MAX30102_BUFFER_SIZE)
            {
                buffer_index = 0;

                /* Calculate heart rate and SpO2 */
                max30102_calculate_hr_spo2(ir_buffer, red_buffer,
                                           MAX30102_BUFFER_SIZE, &latest_data);

                if (latest_data.valid)
                {
                    latest_data.finger_detected = RT_TRUE;

                    /* Output to serial */
                    rt_kprintf("[MAX30102] Heart Rate: %d bpm, SpO2: %d%%\n",
                               latest_data.heart_rate, latest_data.spo2);

                    /* 检测异常并语音播报 */
                    max30102_check_and_alert(&latest_data);
                }
            }
        }
    }
}

/* ========== Initialization ========== */

/**
 * @brief Initialize MAX30102
 */
int max30102_init(void)
{
    rt_err_t ret;
    rt_uint8_t part_id;

    /* Find I2C bus */
    i2c_bus = (struct rt_i2c_bus_device *)rt_device_find(MAX30102_I2C_BUS_NAME);
    if (i2c_bus == RT_NULL)
    {
        rt_kprintf("\n[MAX30102 ERR] I2C bus '%s' not found!\n", MAX30102_I2C_BUS_NAME);
        return -RT_ERROR;
    }

    /* Reset device */
    ret = max30102_reset();
    if (ret != RT_EOK)
    {
        rt_kprintf("[MAX30102 ERR] Reset failed!\n");
        return -RT_ERROR;
    }

    /* Read Part ID to verify communication */
    ret = max30102_read_reg(MAX30102_REG_PART_ID, &part_id);
    if (ret != RT_EOK || part_id != 0x15)
    {
        rt_kprintf("[MAX30102 ERR] Part ID verification failed! (ID=0x%02X)\n", part_id);
        return -RT_ERROR;
    }

    /* Clear FIFO pointers */
    max30102_write_reg(MAX30102_REG_FIFO_WR_PTR, 0x00);
    max30102_write_reg(MAX30102_REG_FIFO_RD_PTR, 0x00);
    max30102_write_reg(MAX30102_REG_OVF_COUNTER, 0x00);

    /* Configure FIFO - 采样平均4次，启用rollover */
    max30102_write_reg(MAX30102_REG_FIFO_CONFIG, 0x5F);  /* Sample averaging=4, FIFO rollover=true, FIFO almost full=15 */

    /* Configure Mode: SpO2 mode */
    max30102_write_reg(MAX30102_REG_MODE_CONFIG, 0x03);  /* SpO2 mode */

    /* Configure SpO2 - 提升采样率到400Hz */
    max30102_write_reg(MAX30102_REG_SPO2_CONFIG, 0x2F);  /* ADC range=4096nA, 400Hz, 411us pulse width */

    /* Configure LED current - 降低到12.7mA避免ADC饱和 */
    max30102_write_reg(MAX30102_REG_LED1_PA, 0x3F);  /* Red LED: 12.7mA */
    max30102_write_reg(MAX30102_REG_LED2_PA, 0x3F);  /* IR LED: 12.7mA */

    /* Enable FIFO almost full interrupt */
    max30102_write_reg(MAX30102_REG_INTR_ENABLE_1, 0x80);

    /* Wait for sensor to stabilize */
    rt_thread_mdelay(100);

    /* Clear FIFO again to discard initial unstable data */
    max30102_write_reg(MAX30102_REG_FIFO_WR_PTR, 0x00);
    max30102_write_reg(MAX30102_REG_FIFO_RD_PTR, 0x00);
    max30102_write_reg(MAX30102_REG_OVF_COUNTER, 0x00);

    /* Configure INT pin */
    rt_pin_mode(MAX30102_INT_PIN, PIN_MODE_INPUT_PULLUP);
    rt_pin_attach_irq(MAX30102_INT_PIN, PIN_IRQ_MODE_FALLING,
                      max30102_int_callback, RT_NULL);
    rt_pin_irq_enable(MAX30102_INT_PIN, PIN_IRQ_ENABLE);

    /* Create semaphore */
    max30102_sem = rt_sem_create("max30102", 0, RT_IPC_FLAG_FIFO);
    if (max30102_sem == RT_NULL)
    {
        rt_kprintf("[MAX30102 ERR] Semaphore creation failed!\n");
        return -RT_ERROR;
    }

    /* Create data acquisition thread */
    max30102_thread = rt_thread_create("max30102",
                                       max30102_thread_entry,
                                       RT_NULL,
                                       2048,
                                       15,
                                       10);
    if (max30102_thread != RT_NULL)
    {
        rt_thread_startup(max30102_thread);
    }
    else
    {
        rt_kprintf("[MAX30102 ERR] Thread creation failed!\n");
        return -RT_ERROR;
    }

    /* 打开UART6用于语音播报 */
    asr_uart = rt_device_find("uart6");
    if (asr_uart != RT_NULL)
    {
        rt_device_open(asr_uart, RT_DEVICE_FLAG_RDWR);
        rt_kprintf("[MAX30102] ASR UART6 opened\n");
    }

    rt_kprintf("\n--- MAX30102 Sensor Initialized ---\n");
    rt_kprintf(" > I2C Bus    : %s\n", MAX30102_I2C_BUS_NAME);
    rt_kprintf(" > I2C Address: 0x%02X\n", MAX30102_I2C_ADDR);
    rt_kprintf(" > INT Pin    : PB8\n");
    rt_kprintf(" > Part ID    : 0x%02X\n", part_id);
    rt_kprintf(" > Sample Rate: %d Hz\n", MAX30102_SAMPLE_RATE);
    rt_kprintf("-----------------------------------\n");

    return RT_EOK;
}
INIT_APP_EXPORT(max30102_init);

/**
 * @brief Get latest data
 */
rt_err_t max30102_get_data(max30102_data_t *data)
{
    if (data == RT_NULL)
        return -RT_ERROR;

    rt_memcpy(data, &latest_data, sizeof(max30102_data_t));
    return RT_EOK;
}

/**
 * @brief Measure heart rate and SpO2 immediately (polling mode)
 * @note This function will block for about 5 seconds to collect samples
 * @param data Pointer to store measurement result
 * @return RT_EOK on success, -RT_ERROR on failure
 */
rt_err_t max30102_measure_now(max30102_data_t *data)
{
    rt_uint32_t red_led, ir_led;
    static rt_uint32_t temp_ir_buffer[MAX30102_BUFFER_SIZE];
    static rt_uint32_t temp_red_buffer[MAX30102_BUFFER_SIZE];
    rt_uint16_t sample_count = 0;
    rt_uint32_t timeout_count = 0;
    rt_uint16_t finger_lost_count = 0;
    const rt_uint32_t MAX_TIMEOUT = 20000;  /* 20 seconds timeout (increased) */
    const rt_uint16_t MAX_FINGER_LOST = 50;  /* Allow 50 consecutive low readings before restart */

    if (data == RT_NULL)
        return -RT_ERROR;

    /* Initialize result */
    rt_memset(data, 0, sizeof(max30102_data_t));

    rt_kprintf("[MAX30102] Starting immediate measurement...\n");

    /* Disable FIFO interrupt to prevent competition with background thread */
    max30102_write_reg(MAX30102_REG_INTR_ENABLE_1, 0x00);

    /* Clear FIFO pointers to ensure fresh data */
    max30102_write_reg(MAX30102_REG_FIFO_WR_PTR, 0x00);
    max30102_write_reg(MAX30102_REG_FIFO_RD_PTR, 0x00);
    max30102_write_reg(MAX30102_REG_OVF_COUNTER, 0x00);

    /* Wait for sensor to stabilize */
    rt_thread_mdelay(100);

    rt_kprintf("[MAX30102] Waiting for finger detection...\n");

    /* Wait for initial finger detection (max 5 seconds) */
    rt_uint32_t wait_count = 0;
    while (wait_count < 5000)
    {
        if (max30102_read_fifo(&red_led, &ir_led) == RT_EOK)
        {
            if (ir_led > MAX30102_FINGER_THRESHOLD)
            {
                rt_kprintf("[MAX30102] Finger detected! IR=%u, Starting collection...\n", ir_led);
                break;
            }
        }
        rt_thread_mdelay(10);
        wait_count += 10;
    }

    if (wait_count >= 5000)
    {
        rt_kprintf("[MAX30102] Timeout: No finger detected (IR threshold=%u)\n", MAX30102_FINGER_THRESHOLD);

        /* Re-enable FIFO interrupt for background thread */
        max30102_write_reg(MAX30102_REG_FIFO_WR_PTR, 0x00);
        max30102_write_reg(MAX30102_REG_FIFO_RD_PTR, 0x00);
        max30102_write_reg(MAX30102_REG_OVF_COUNTER, 0x00);
        max30102_write_reg(MAX30102_REG_INTR_ENABLE_1, 0x80);

        return -RT_ERROR;
    }

    /* Collect samples by polling */
    while (sample_count < MAX30102_BUFFER_SIZE && timeout_count < MAX_TIMEOUT)
    {
        if (max30102_read_fifo(&red_led, &ir_led) == RT_EOK)
        {
            /* Check if finger is detected */
            if (ir_led > MAX30102_FINGER_THRESHOLD)
            {
                temp_ir_buffer[sample_count] = ir_led;
                temp_red_buffer[sample_count] = red_led;
                sample_count++;
                finger_lost_count = 0;  /* Reset lost counter */

                /* Show progress every 100 samples */
                if (sample_count % 100 == 0)
                {
                    rt_kprintf("[MAX30102] Progress: %d/%d samples (IR=%u)\n",
                               sample_count, MAX30102_BUFFER_SIZE, ir_led);
                }
            }
            else
            {
                /* Finger signal weak, but allow some tolerance */
                finger_lost_count++;

                /* Only restart if finger is lost for too long */
                if (finger_lost_count >= MAX_FINGER_LOST && sample_count > 0)
                {
                    rt_kprintf("[MAX30102] Finger removed (IR=%u), restarting... (had %d samples)\n",
                               ir_led, sample_count);
                    sample_count = 0;
                    finger_lost_count = 0;
                }
            }
        }

        /* Small delay between samples */
        rt_thread_mdelay(10);
        timeout_count += 10;
    }

    /* Check if we collected enough samples */
    if (sample_count < MAX30102_BUFFER_SIZE)
    {
        rt_kprintf("[MAX30102] Measurement timeout - only collected %d/%d samples\n",
                   sample_count, MAX30102_BUFFER_SIZE);

        /* Re-enable FIFO interrupt for background thread */
        max30102_write_reg(MAX30102_REG_FIFO_WR_PTR, 0x00);
        max30102_write_reg(MAX30102_REG_FIFO_RD_PTR, 0x00);
        max30102_write_reg(MAX30102_REG_OVF_COUNTER, 0x00);
        max30102_write_reg(MAX30102_REG_INTR_ENABLE_1, 0x80);

        return -RT_ERROR;
    }

    rt_kprintf("[MAX30102] Samples collected, calculating...\n");

    /* Calculate heart rate and SpO2 */
    max30102_calculate_hr_spo2(temp_ir_buffer, temp_red_buffer, MAX30102_BUFFER_SIZE, data);

    /* Re-enable FIFO interrupt for background thread */
    max30102_write_reg(MAX30102_REG_FIFO_WR_PTR, 0x00);
    max30102_write_reg(MAX30102_REG_FIFO_RD_PTR, 0x00);
    max30102_write_reg(MAX30102_REG_OVF_COUNTER, 0x00);
    max30102_write_reg(MAX30102_REG_INTR_ENABLE_1, 0x80);

    /* Check if measurement is valid */
    if (data->valid)
    {
        data->finger_detected = RT_TRUE;
        rt_kprintf("[MAX30102] Measurement complete: HR=%d bpm, SpO2=%d%%\n",
                   data->heart_rate, data->spo2);
        return RT_EOK;
    }
    else
    {
        rt_kprintf("[MAX30102] Measurement failed - data invalid (algorithm rejected)\n");
        return -RT_ERROR;
    }
}

/* ========== Finsh Test Commands ========== */
#ifdef RT_USING_FINSH
#include <finsh.h>

static void max30102_test(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("Usage:\n");
        rt_kprintf("  max30102_test check   - Check finger detection\n");
        rt_kprintf("  max30102_test data    - Get latest measurement data\n");
        rt_kprintf("  max30102_test raw     - Show raw RED/IR LED values\n");
        rt_kprintf("  max30102_test measure - Measure heart rate and SpO2 (polling mode)\n");
        rt_kprintf("  max30102_test debug   - Show debug information\n");
        rt_kprintf("  max30102_test reset   - Reset sensor\n");
        return;
    }

    if (rt_strcmp(argv[1], "check") == 0)
    {
        rt_bool_t finger = max30102_check_finger();
        rt_kprintf("[MAX30102] Finger %s\n", finger ? "detected" : "not detected");
    }
    else if (rt_strcmp(argv[1], "data") == 0)
    {
        max30102_data_t data;
        max30102_get_data(&data);

        if (data.valid && data.finger_detected)
        {
            rt_kprintf("[MAX30102] Heart Rate: %d bpm, SpO2: %d%%\n",
                       data.heart_rate, data.spo2);
        }
        else
        {
            rt_kprintf("[MAX30102] No valid data (finger not detected or insufficient samples)\n");
        }
    }
    else if (rt_strcmp(argv[1], "raw") == 0)
    {
        rt_uint32_t red_led, ir_led;
        if (max30102_read_fifo(&red_led, &ir_led) == RT_EOK)
        {
            rt_kprintf("[MAX30102] Raw values:\n");
            rt_kprintf("  RED LED : %u\n", red_led);
            rt_kprintf("  IR LED  : %u\n", ir_led);
            rt_kprintf("  Threshold: %u\n", MAX30102_FINGER_THRESHOLD);
            rt_kprintf("  Status  : %s\n", (ir_led > MAX30102_FINGER_THRESHOLD) ? "DETECTED" : "NOT DETECTED");
        }
        else
        {
            rt_kprintf("[MAX30102] Failed to read FIFO data\n");
        }
    }
    else if (rt_strcmp(argv[1], "debug") == 0)
    {
        rt_kprintf("[MAX30102] Debug Information:\n");
        rt_kprintf("  Interrupt Count: %u\n", interrupt_count);
        rt_kprintf("  Measurement Active: %s\n", measurement_active ? "Yes" : "No");
        rt_kprintf("  Buffer Index: %u / %u\n", buffer_index, MAX30102_BUFFER_SIZE);
        rt_kprintf("  Finger Threshold: %u\n", MAX30102_FINGER_THRESHOLD);
    }
    else if (rt_strcmp(argv[1], "measure") == 0)
    {
        rt_uint32_t red_led, ir_led;
        static rt_uint32_t temp_ir_buffer[MAX30102_BUFFER_SIZE];
        static rt_uint32_t temp_red_buffer[MAX30102_BUFFER_SIZE];
        max30102_data_t result = {0};
        rt_uint16_t sample_count = 0;

        rt_kprintf("[MAX30102] Starting measurement (polling mode)...\n");

        /* Disable FIFO interrupt to prevent competition with background thread */
        max30102_write_reg(MAX30102_REG_INTR_ENABLE_1, 0x00);

        /* Clear FIFO pointers to ensure fresh data */
        max30102_write_reg(MAX30102_REG_FIFO_WR_PTR, 0x00);
        max30102_write_reg(MAX30102_REG_FIFO_RD_PTR, 0x00);
        max30102_write_reg(MAX30102_REG_OVF_COUNTER, 0x00);

        /* Wait for sensor to stabilize */
        rt_thread_mdelay(50);

        rt_kprintf("[MAX30102] Please place your finger on the sensor and keep still.\n");
        rt_kprintf("[MAX30102] Collecting %d samples...\n", MAX30102_BUFFER_SIZE);

        /* Collect samples by polling */
        while (sample_count < MAX30102_BUFFER_SIZE)
        {
            if (max30102_read_fifo(&red_led, &ir_led) == RT_EOK)
            {
                /* Check if finger is detected */
                if (ir_led > MAX30102_FINGER_THRESHOLD)
                {
                    temp_ir_buffer[sample_count] = ir_led;
                    temp_red_buffer[sample_count] = red_led;
                    sample_count++;

                    /* Show progress every 50 samples */
                    if (sample_count % 50 == 0)
                    {
                        rt_kprintf("[MAX30102] Progress: %d/%d samples\n", sample_count, MAX30102_BUFFER_SIZE);
                    }
                }
                else
                {
                    if (sample_count > 0)
                    {
                        rt_kprintf("[MAX30102] Finger removed, restarting...\n");
                        sample_count = 0;
                    }
                }
            }

            /* Small delay between samples */
            rt_thread_mdelay(10);
        }

        rt_kprintf("[MAX30102] Samples collected, calculating...\n");

        /* Calculate heart rate and SpO2 */
        max30102_calculate_hr_spo2(temp_ir_buffer, temp_red_buffer, MAX30102_BUFFER_SIZE, &result);

        /* Display results */
        if (result.valid)
        {
            rt_kprintf("\n[MAX30102] ===== Measurement Results =====\n");
            rt_kprintf("[MAX30102] Heart Rate: %d bpm\n", result.heart_rate);
            rt_kprintf("[MAX30102] SpO2: %d%%\n", result.spo2);
            rt_kprintf("[MAX30102] ==============================\n");
        }
        else
        {
            rt_kprintf("[MAX30102] Measurement failed - data invalid\n");
            rt_kprintf("[MAX30102] Please ensure finger is properly placed and try again.\n");
        }

        /* Re-enable FIFO interrupt for background thread */
        max30102_write_reg(MAX30102_REG_FIFO_WR_PTR, 0x00);
        max30102_write_reg(MAX30102_REG_FIFO_RD_PTR, 0x00);
        max30102_write_reg(MAX30102_REG_OVF_COUNTER, 0x00);
        max30102_write_reg(MAX30102_REG_INTR_ENABLE_1, 0x80);
    }
    else if (rt_strcmp(argv[1], "reset") == 0)
    {
        if (max30102_reset() == RT_EOK)
            rt_kprintf("[MAX30102] Reset successful\n");
        else
            rt_kprintf("[MAX30102] Reset failed\n");
    }
    else
    {
        rt_kprintf("[MAX30102] Invalid command. See 'max30102_test'.\n");
    }
}
MSH_CMD_EXPORT(max30102_test, Test MAX30102 heart rate and SpO2 sensor);

#endif /* RT_USING_FINSH */
