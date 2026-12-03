#include "sentinel/sensor.h"

#include <stddef.h>

int sentinel_sample_validate(const sentinel_sample_t *sample)
{
    if (sample == NULL || !sample->valid || sample->temperature_centi_c < -4000 ||
        sample->temperature_centi_c > 12500 || sample->humidity_centi_pct > 10000U ||
        sample->vibration_rms_mg > SENTINEL_MAX_CRITICAL_MG ||
        sample->simulated_battery_pct > 100U) {
        return -1;
    }
    return 0;
}
