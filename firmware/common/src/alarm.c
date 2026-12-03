#include "sentinel/alarm.h"

#include "sentinel/config.h"
#include "sentinel/sensor.h"

static sentinel_alarm_state_t classify(uint16_t vibration_mg, const sentinel_config_t *config)
{
    if (vibration_mg >= config->critical_threshold_mg) {
        return SENTINEL_ALARM_CRITICAL;
    }
    if (vibration_mg >= config->warning_threshold_mg) {
        return SENTINEL_ALARM_WARNING;
    }
    return SENTINEL_ALARM_NORMAL;
}

sentinel_alarm_state_t sentinel_alarm_update(sentinel_alarm_state_t previous,
                                             const sentinel_sample_t *sample,
                                             const sentinel_config_t *config)
{
    uint16_t warning_clear;
    uint16_t critical_clear;

    if (sample == NULL || config == NULL || !sample->valid ||
        sentinel_sample_validate(sample) != 0 || sentinel_config_validate(config) != 0) {
        return SENTINEL_ALARM_SENSOR_FAULT;
    }

    warning_clear = config->warning_threshold_mg > SENTINEL_ALARM_HYSTERESIS_MG ?
                    (uint16_t)(config->warning_threshold_mg - SENTINEL_ALARM_HYSTERESIS_MG) : 0U;
    critical_clear = config->critical_threshold_mg > SENTINEL_ALARM_HYSTERESIS_MG ?
                     (uint16_t)(config->critical_threshold_mg - SENTINEL_ALARM_HYSTERESIS_MG) : 0U;

    switch (previous) {
    case SENTINEL_ALARM_WARNING:
        if (sample->vibration_rms_mg >= config->critical_threshold_mg) {
            return SENTINEL_ALARM_CRITICAL;
        }
        if (sample->vibration_rms_mg < warning_clear) {
            return SENTINEL_ALARM_NORMAL;
        }
        return SENTINEL_ALARM_WARNING;
    case SENTINEL_ALARM_CRITICAL:
        if (sample->vibration_rms_mg >= critical_clear) {
            return SENTINEL_ALARM_CRITICAL;
        }
        return classify(sample->vibration_rms_mg, config);
    case SENTINEL_ALARM_SENSOR_FAULT:
    case SENTINEL_ALARM_NORMAL:
    default:
        return classify(sample->vibration_rms_mg, config);
    }
}

const char *sentinel_alarm_name(sentinel_alarm_state_t state)
{
    switch (state) {
    case SENTINEL_ALARM_NORMAL: return "NORMAL";
    case SENTINEL_ALARM_WARNING: return "WARNING";
    case SENTINEL_ALARM_CRITICAL: return "CRITICAL";
    case SENTINEL_ALARM_SENSOR_FAULT: return "SENSOR_FAULT";
    default: return "UNKNOWN";
    }
}
