#include "sentinel/sensor_sim.h"

#include <stddef.h>

void sentinel_sensor_sim_init(sentinel_sensor_sim_t *sim, sentinel_sensor_profile_t profile)
{
    if (sim == NULL) {
        return;
    }
    sim->profile = profile;
    sim->sample_count = 0U;
}

int sentinel_sensor_sim_read(void *context, sentinel_sample_t *sample)
{
    sentinel_sensor_sim_t *sim = context;
    sentinel_sensor_profile_t selected;

    if (sim == NULL || sample == NULL) {
        return -1;
    }

    selected = sim->profile;
    if (selected == SENTINEL_PROFILE_SEQUENCE) {
        /* Six samples per phase make each state visible in the default 1 s demo. */
        selected = (sentinel_sensor_profile_t)((sim->sample_count / 6U) % 4U);
    }
    sim->sample_count++;

    sample->valid = true;
    sample->simulated_battery_pct = 95U;
    switch (selected) {
    case SENTINEL_PROFILE_NORMAL:
        sample->temperature_centi_c = 2480;
        sample->humidity_centi_pct = 4520U;
        sample->vibration_rms_mg = 500U;
        break;
    case SENTINEL_PROFILE_WARNING:
        sample->temperature_centi_c = 2760;
        sample->humidity_centi_pct = 4900U;
        sample->vibration_rms_mg = 1750U;
        break;
    case SENTINEL_PROFILE_CRITICAL:
        sample->temperature_centi_c = 3140;
        sample->humidity_centi_pct = 5200U;
        sample->vibration_rms_mg = 3200U;
        break;
    case SENTINEL_PROFILE_SENSOR_FAULT:
        sample->temperature_centi_c = 0;
        sample->humidity_centi_pct = 0U;
        sample->vibration_rms_mg = 0U;
        sample->valid = false;
        break;
    case SENTINEL_PROFILE_SEQUENCE:
    default:
        return -1;
    }
    return 0;
}
