/* filename: app_sensor_hub.h */

#ifndef __APP_SENSOR_HUB_H__
#define __APP_SENSOR_HUB_H__

#include <rtthread.h>

/* 传感器数据结构 */
typedef struct {
    float temperature;
    float humidity;
    rt_bool_t dht11_valid;

    uint32_t mq2_raw;
    float mq2_voltage;
    rt_bool_t mq2_valid;

    int32_t heart_rate;
    int32_t spo2;
    rt_bool_t max30102_valid;

    rt_tick_t last_update;
} sensor_hub_data_t;

/* 获取传感器数据 */
rt_err_t sensor_hub_get_data(sensor_hub_data_t *data);

#endif /* __APP_SENSOR_HUB_H__ */
