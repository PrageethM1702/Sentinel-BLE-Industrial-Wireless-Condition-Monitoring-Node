#include "app_state.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "sentinel/alarm.h"
#include "sentinel/config.h"
#include "sentinel/sensor.h"
#include "settings_store.h"

LOG_MODULE_REGISTER(sentinel_state, LOG_LEVEL_INF);

static sentinel_config_t current_config;
static sentinel_sample_t current_sample;
static sentinel_alarm_state_t current_alarm = SENTINEL_ALARM_NORMAL;
K_MUTEX_DEFINE(state_mutex);

void sentinel_state_init(const sentinel_config_t *config)
{
    sentinel_config_t defaults;

    sentinel_config_defaults(&defaults);
    current_config = (config != NULL && sentinel_config_validate(config) == 0) ? *config : defaults;
    current_sample.valid = false;
    current_alarm = SENTINEL_ALARM_SENSOR_FAULT;
}

void sentinel_state_snapshot(sentinel_config_t *config, sentinel_sample_t *sample,
                             sentinel_alarm_state_t *alarm)
{
    k_mutex_lock(&state_mutex, K_FOREVER);
    if (config != NULL) *config = current_config;
    if (sample != NULL) *sample = current_sample;
    if (alarm != NULL) *alarm = current_alarm;
    k_mutex_unlock(&state_mutex);
}

int sentinel_state_update_config(uint8_t setting_id, uint16_t value)
{
    sentinel_config_t candidate;
    int rc;

    k_mutex_lock(&state_mutex, K_FOREVER);
    candidate = current_config;
    switch (setting_id) {
    case SENTINEL_SETTING_INTERVAL:
        rc = sentinel_config_set_interval(&candidate, value);
        break;
    case SENTINEL_SETTING_WARNING:
        rc = sentinel_config_set_warning(&candidate, value);
        break;
    case SENTINEL_SETTING_CRITICAL:
        rc = sentinel_config_set_critical(&candidate, value);
        break;
    default:
        rc = -1;
        break;
    }
    if (rc == 0) {
        current_config = candidate;
    }
    k_mutex_unlock(&state_mutex);

    if (rc == 0) {
        sentinel_settings_schedule_save(&candidate);
        LOG_INF("configuration accepted: interval=%u ms warning=%u mg critical=%u mg",
                candidate.interval_ms, candidate.warning_threshold_mg,
                candidate.critical_threshold_mg);
    }
    return rc;
}

bool sentinel_state_process_sample(const sentinel_sample_t *sample)
{
    sentinel_alarm_state_t previous;
    sentinel_config_t config;

    if (sample == NULL) {
        return false;
    }

    k_mutex_lock(&state_mutex, K_FOREVER);
    previous = current_alarm;
    config = current_config;
    current_sample = *sample;
    current_alarm = sentinel_alarm_update(previous, sample, &config);
    k_mutex_unlock(&state_mutex);
    return current_alarm != previous;
}
