#include "sentinel/config.h"

#include "sentinel/protocol.h"

void sentinel_config_defaults(sentinel_config_t *config)
{
    if (config == NULL) {
        return;
    }

    config->interval_ms = SENTINEL_DEFAULT_INTERVAL_MS;
    config->warning_threshold_mg = SENTINEL_DEFAULT_WARNING_MG;
    config->critical_threshold_mg = SENTINEL_DEFAULT_CRITICAL_MG;
}

int sentinel_config_validate(const sentinel_config_t *config)
{
    if (config == NULL ||
        config->interval_ms < SENTINEL_MIN_INTERVAL_MS ||
        config->interval_ms > SENTINEL_MAX_INTERVAL_MS ||
        config->warning_threshold_mg < SENTINEL_MIN_WARNING_MG ||
        config->critical_threshold_mg > SENTINEL_MAX_CRITICAL_MG ||
        config->critical_threshold_mg <= config->warning_threshold_mg ||
        (uint32_t)config->critical_threshold_mg - config->warning_threshold_mg <
            SENTINEL_MIN_THRESHOLD_GAP_MG) {
        return -1;
    }

    return 0;
}

int sentinel_config_set_interval(sentinel_config_t *config, uint16_t interval_ms)
{
    sentinel_config_t candidate;

    if (config == NULL) {
        return -1;
    }
    candidate = *config;
    candidate.interval_ms = interval_ms;
    if (sentinel_config_validate(&candidate) != 0) {
        return -1;
    }
    *config = candidate;
    return 0;
}

int sentinel_config_set_warning(sentinel_config_t *config, uint16_t threshold_mg)
{
    sentinel_config_t candidate;

    if (config == NULL) {
        return -1;
    }
    candidate = *config;
    candidate.warning_threshold_mg = threshold_mg;
    if (sentinel_config_validate(&candidate) != 0) {
        return -1;
    }
    *config = candidate;
    return 0;
}

int sentinel_config_set_critical(sentinel_config_t *config, uint16_t threshold_mg)
{
    sentinel_config_t candidate;

    if (config == NULL) {
        return -1;
    }
    candidate = *config;
    candidate.critical_threshold_mg = threshold_mg;
    if (sentinel_config_validate(&candidate) != 0) {
        return -1;
    }
    *config = candidate;
    return 0;
}

int sentinel_config_encode(const sentinel_config_t *config, uint8_t *out, size_t out_len)
{
    if (config == NULL || out == NULL || out_len < 6U ||
        sentinel_config_validate(config) != 0) {
        return -1;
    }

    sentinel_encode_u16_le(config->interval_ms, &out[0]);
    sentinel_encode_u16_le(config->warning_threshold_mg, &out[2]);
    sentinel_encode_u16_le(config->critical_threshold_mg, &out[4]);
    return 0;
}

int sentinel_config_decode(const uint8_t *data, size_t data_len, sentinel_config_t *out)
{
    sentinel_config_t candidate;

    if (data == NULL || out == NULL || data_len != 6U) {
        return -1;
    }

    candidate.interval_ms = sentinel_decode_u16_le(&data[0]);
    candidate.warning_threshold_mg = sentinel_decode_u16_le(&data[2]);
    candidate.critical_threshold_mg = sentinel_decode_u16_le(&data[4]);
    if (sentinel_config_validate(&candidate) != 0) {
        return -1;
    }

    *out = candidate;
    return 0;
}
