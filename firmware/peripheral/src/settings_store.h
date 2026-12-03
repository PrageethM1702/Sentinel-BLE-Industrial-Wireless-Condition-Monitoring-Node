#ifndef SENTINEL_SETTINGS_STORE_H
#define SENTINEL_SETTINGS_STORE_H

#include "sentinel/types.h"

int sentinel_settings_load(sentinel_config_t *config);
void sentinel_settings_schedule_save(const sentinel_config_t *config);

#endif
