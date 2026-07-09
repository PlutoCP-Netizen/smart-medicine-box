/* filename: app_max30102.h */
/* MAX30102 Heart Rate & SpO2 Sensor Driver - Smart Medicine Box Project */

#ifndef __APP_MAX30102_H__
#define __APP_MAX30102_H__

#include <rtthread.h>

/* MAX30102 I2C Configuration */
#define MAX30102_I2C_BUS_NAME   "i2c1"          /* I2C bus device name */
#define MAX30102_I2C_ADDR       0x57            /* 7-bit address (0xAE >> 1) */

/* MAX30102 INT Pin Configuration */
#define MAX30102_INT_PIN        GET_PIN(B, 8)   /* Interrupt pin: PB8 */

/* MAX30102 Register Addresses */
#define MAX30102_REG_INTR_STATUS_1      0x00
#define MAX30102_REG_INTR_STATUS_2      0x01
#define MAX30102_REG_INTR_ENABLE_1      0x02
#define MAX30102_REG_INTR_ENABLE_2      0x03
#define MAX30102_REG_FIFO_WR_PTR        0x04
#define MAX30102_REG_OVF_COUNTER        0x05
#define MAX30102_REG_FIFO_RD_PTR        0x06
#define MAX30102_REG_FIFO_DATA          0x07
#define MAX30102_REG_FIFO_CONFIG        0x08
#define MAX30102_REG_MODE_CONFIG        0x09
#define MAX30102_REG_SPO2_CONFIG        0x0A
#define MAX30102_REG_LED1_PA            0x0C    /* Red LED */
#define MAX30102_REG_LED2_PA            0x0D    /* IR LED */
#define MAX30102_REG_PILOT_PA           0x10
#define MAX30102_REG_MULTI_LED_CTRL1    0x11
#define MAX30102_REG_MULTI_LED_CTRL2    0x12
#define MAX30102_REG_TEMP_INTR          0x1F
#define MAX30102_REG_TEMP_FRAC          0x20
#define MAX30102_REG_TEMP_CONFIG        0x21
#define MAX30102_REG_PROX_INT_THRESH    0x30
#define MAX30102_REG_REV_ID             0xFE
#define MAX30102_REG_PART_ID            0xFF

/* Algorithm Configuration */
#define MAX30102_SAMPLE_RATE            100     /* 100Hz sampling rate */
#define MAX30102_BUFFER_SIZE            500     /* 5 seconds buffer */
#define MAX30102_FIFO_DEPTH             32      /* FIFO depth */

/* Finger Detection Threshold */
#define MAX30102_FINGER_THRESHOLD       1000    /* IR signal threshold (lowered for easier debugging) */

/* Data Structure */
typedef struct {
    rt_int32_t heart_rate;          /* Heart rate (bpm) */
    rt_int32_t spo2;                /* SpO2 (%) */
    rt_bool_t  valid;               /* Data valid flag */
    rt_bool_t  finger_detected;     /* Finger detection flag */
} max30102_data_t;

/* ========== API Functions ========== */

/* Initialization */
int max30102_init(void);

/* Data Acquisition */
rt_err_t max30102_read_fifo(rt_uint32_t *red_led, rt_uint32_t *ir_led);
rt_bool_t max30102_check_finger(void);

/* Algorithm Processing */
void max30102_calculate_hr_spo2(rt_uint32_t *ir_buffer, rt_uint32_t *red_buffer,
                                 rt_int32_t buffer_len, max30102_data_t *result);

/* Control Functions */
rt_err_t max30102_start_measurement(void);
rt_err_t max30102_stop_measurement(void);
rt_err_t max30102_reset(void);

/* Get Latest Data */
rt_err_t max30102_get_data(max30102_data_t *data);

/* Immediate Measurement (Polling Mode) */
rt_err_t max30102_measure_now(max30102_data_t *data);

#endif /* __APP_MAX30102_H__ */
