#ifndef SENTINEL_PERIPHERAL_APP_STATE_H
#define SENTINEL_PERIPHERAL_APP_STATE_H

#include <stdbool.h>
#include <stdint.h>

#include "sentinel/types.h"

void sentinel_state_init(const sentinel_config_t *config);
void sentinel_state_snapshot(sentinel_config_t *config, sentinel_sample_t *sample,
                             sentinel_alarm_state_t *alarm);
int sentinel_state_update_config(uint8_t setting_id, uint16_t value);
bool sentinel_state_process_sample(const sentinel_sample_t *sample);

#define SENTINEL_SETTING_INTERVAL 0U
#define SENTINEL_SETTING_WARNING 1U
#define SENTINEL_SETTING_CRITICAL 2U

#endif
