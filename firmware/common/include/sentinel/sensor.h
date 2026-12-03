#ifndef SENTINEL_SENSOR_H
#define SENTINEL_SENSOR_H

#include "sentinel/types.h"

typedef struct {
    int (*read)(void *context, sentinel_sample_t *sample);
    void *context;
} sentinel_sensor_t;

int sentinel_sample_validate(const sentinel_sample_t *sample);

#endif
