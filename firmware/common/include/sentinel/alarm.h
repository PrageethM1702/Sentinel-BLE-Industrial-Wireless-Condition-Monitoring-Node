#ifndef SENTINEL_ALARM_H
#define SENTINEL_ALARM_H

#include "sentinel/types.h"

#define SENTINEL_ALARM_HYSTERESIS_MG 100U

sentinel_alarm_state_t sentinel_alarm_update(sentinel_alarm_state_t previous,
                                             const sentinel_sample_t *sample,
                                             const sentinel_config_t *config);
const char *sentinel_alarm_name(sentinel_alarm_state_t state);

#endif
