#ifndef SENTINEL_SENSOR_NRF52840_H
#define SENTINEL_SENSOR_NRF52840_H

#include "sentinel/sensor.h"

int sentinel_sensor_nrf52840_init(sentinel_sensor_t *sensor);
int sentinel_sensor_nrf52840_read(void *context, sentinel_sample_t *sample);

#endif
