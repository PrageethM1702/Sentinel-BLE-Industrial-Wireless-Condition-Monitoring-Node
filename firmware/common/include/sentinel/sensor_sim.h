#ifndef SENTINEL_SENSOR_SIM_H
#define SENTINEL_SENSOR_SIM_H

#include "sentinel/types.h"

typedef struct {
    sentinel_sensor_profile_t profile;
    uint32_t sample_count;
} sentinel_sensor_sim_t;

void sentinel_sensor_sim_init(sentinel_sensor_sim_t *sim, sentinel_sensor_profile_t profile);
int sentinel_sensor_sim_read(void *context, sentinel_sample_t *sample);

#endif
