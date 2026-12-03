#ifndef SENTINEL_CONFIG_H
#define SENTINEL_CONFIG_H

#include <stddef.h>
#include <stdint.h>

#include "sentinel/types.h"

void sentinel_config_defaults(sentinel_config_t *config);
int sentinel_config_validate(const sentinel_config_t *config);
int sentinel_config_set_interval(sentinel_config_t *config, uint16_t interval_ms);
int sentinel_config_set_warning(sentinel_config_t *config, uint16_t threshold_mg);
int sentinel_config_set_critical(sentinel_config_t *config, uint16_t threshold_mg);

/* Stable little-endian six-byte representation for persistence and host tests. */
int sentinel_config_encode(const sentinel_config_t *config, uint8_t *out, size_t out_len);
int sentinel_config_decode(const uint8_t *data, size_t data_len, sentinel_config_t *out);

#endif
