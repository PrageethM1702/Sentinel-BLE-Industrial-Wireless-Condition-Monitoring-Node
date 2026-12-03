#include <stdio.h>
#include <string.h>

#include "sentinel/alarm.h"
#include "sentinel/config.h"
#include "sentinel/link_state.h"
#include "sentinel/protocol.h"
#include "sentinel/sensor.h"
#include "sentinel/sensor_sim.h"

static unsigned int tests_run;
static unsigned int assertions_failed;

#define CHECK(condition) do { \
    tests_run++; \
    if (!(condition)) { \
        assertions_failed++; \
        (void)printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
    } \
} while (0)

static void test_wire_encoding(void)
{
    uint8_t bytes[4];
    uint8_t active = 9U;

    sentinel_encode_u16_le(0x1234U, bytes);
    CHECK(bytes[0] == 0x34U && bytes[1] == 0x12U);
    CHECK(sentinel_decode_u16_le(bytes) == 0x1234U);
    sentinel_encode_i16_le(-250, bytes);
    CHECK(sentinel_decode_i16_le(bytes) == -250);
    sentinel_encode_u32_le(0x78563412UL, bytes);
    CHECK(bytes[0] == 0x12U && bytes[1] == 0x34U && bytes[2] == 0x56U && bytes[3] == 0x78U);
    CHECK(sentinel_decode_u32_le(bytes) == 0x78563412UL);
    bytes[0] = 1U;
    CHECK(sentinel_decode_alarm(bytes, 1U, &active) == 0 && active == 1U);
    bytes[0] = 2U;
    CHECK(sentinel_decode_alarm(bytes, 1U, &active) != 0);
    CHECK(sentinel_decode_alarm(bytes, 2U, &active) != 0);
}

static void test_configuration_boundaries_and_roundtrip(void)
{
    sentinel_config_t config;
    sentinel_config_t restored;
    sentinel_config_t before;
    uint8_t encoded[6];

    sentinel_config_defaults(&config);
    CHECK(sentinel_config_validate(&config) == 0);
    CHECK(config.interval_ms == 1000U);
    CHECK(config.warning_threshold_mg == 1500U && config.critical_threshold_mg == 2500U);
    CHECK(sentinel_config_set_interval(&config, SENTINEL_MIN_INTERVAL_MS) == 0);
    CHECK(sentinel_config_set_interval(&config, SENTINEL_MAX_INTERVAL_MS) == 0);
    before = config;
    CHECK(sentinel_config_set_interval(&config, SENTINEL_MIN_INTERVAL_MS - 1U) != 0);
    CHECK(memcmp(&config, &before, sizeof(config)) == 0);
    CHECK(sentinel_config_set_interval(&config, SENTINEL_MAX_INTERVAL_MS + 1U) != 0);
    CHECK(sentinel_config_set_warning(&config, SENTINEL_MIN_WARNING_MG) == 0);
    CHECK(sentinel_config_set_critical(&config, SENTINEL_MAX_CRITICAL_MG) == 0);
    before = config;
    CHECK(sentinel_config_set_warning(&config, SENTINEL_MAX_CRITICAL_MG) != 0);
    CHECK(memcmp(&config, &before, sizeof(config)) == 0);
    CHECK(sentinel_config_encode(&config, encoded, sizeof(encoded)) == 0);
    CHECK(sentinel_config_decode(encoded, sizeof(encoded), &restored) == 0);
    CHECK(memcmp(&config, &restored, sizeof(config)) == 0);
    CHECK(sentinel_config_decode(encoded, sizeof(encoded) - 1U, &restored) != 0);
    encoded[2] = 0xffU;
    encoded[3] = 0xffU;
    CHECK(sentinel_config_decode(encoded, sizeof(encoded), &restored) != 0);
}

static sentinel_sample_t sample_with_vibration(uint16_t vibration)
{
    sentinel_sample_t sample = {
        .temperature_centi_c = 2500,
        .humidity_centi_pct = 5000U,
        .vibration_rms_mg = vibration,
        .simulated_battery_pct = 95U,
        .valid = true
    };
    return sample;
}

static void test_sensor_validation_and_profiles(void)
{
    sentinel_sample_t sample = sample_with_vibration(500U);
    sentinel_sensor_sim_t sim;

    CHECK(sentinel_sample_validate(&sample) == 0);
    sample.temperature_centi_c = -4000;
    sample.humidity_centi_pct = 10000U;
    sample.vibration_rms_mg = 20000U;
    CHECK(sentinel_sample_validate(&sample) == 0);
    sample.temperature_centi_c = -4001;
    CHECK(sentinel_sample_validate(&sample) != 0);
    sample.temperature_centi_c = 2500;
    sample.humidity_centi_pct = 10001U;
    CHECK(sentinel_sample_validate(&sample) != 0);
    sample.humidity_centi_pct = 5000U;
    sample.vibration_rms_mg = 20001U;
    CHECK(sentinel_sample_validate(&sample) != 0);
    sample.vibration_rms_mg = 500U;
    sample.simulated_battery_pct = 101U;
    CHECK(sentinel_sample_validate(&sample) != 0);
    sample.simulated_battery_pct = 95U;
    sample.valid = false;
    CHECK(sentinel_sample_validate(&sample) != 0);

    sentinel_sensor_sim_init(&sim, SENTINEL_PROFILE_NORMAL);
    CHECK(sentinel_sensor_sim_read(&sim, &sample) == 0 && sample.valid && sample.vibration_rms_mg == 500U);
    sentinel_sensor_sim_init(&sim, SENTINEL_PROFILE_WARNING);
    CHECK(sentinel_sensor_sim_read(&sim, &sample) == 0 && sample.valid && sample.vibration_rms_mg == 1750U);
    sentinel_sensor_sim_init(&sim, SENTINEL_PROFILE_CRITICAL);
    CHECK(sentinel_sensor_sim_read(&sim, &sample) == 0 && sample.valid && sample.vibration_rms_mg == 3200U);
    sentinel_sensor_sim_init(&sim, SENTINEL_PROFILE_SENSOR_FAULT);
    CHECK(sentinel_sensor_sim_read(&sim, &sample) == 0 && !sample.valid);
    sentinel_sensor_sim_init(&sim, SENTINEL_PROFILE_SEQUENCE);
    CHECK(sentinel_sensor_sim_read(&sim, &sample) == 0 && sample.valid && sample.vibration_rms_mg == 500U);
    for (int i = 0; i < 6; ++i) (void)sentinel_sensor_sim_read(&sim, &sample);
    CHECK(sample.valid && sample.vibration_rms_mg == 1750U);
    for (int i = 0; i < 6; ++i) (void)sentinel_sensor_sim_read(&sim, &sample);
    CHECK(sample.valid && sample.vibration_rms_mg == 3200U);
}

static void test_alarm_transitions_and_hysteresis(void)
{
    sentinel_config_t config;
    sentinel_sample_t sample;
    sentinel_alarm_state_t state = SENTINEL_ALARM_NORMAL;

    sentinel_config_defaults(&config);
    sample = sample_with_vibration(1499U);
    CHECK(sentinel_alarm_update(state, &sample, &config) == SENTINEL_ALARM_NORMAL);
    sample.vibration_rms_mg = 1500U;
    state = sentinel_alarm_update(state, &sample, &config);
    CHECK(state == SENTINEL_ALARM_WARNING);
    sample.vibration_rms_mg = 1400U;
    CHECK(sentinel_alarm_update(state, &sample, &config) == SENTINEL_ALARM_WARNING);
    sample.vibration_rms_mg = 1399U;
    state = sentinel_alarm_update(state, &sample, &config);
    CHECK(state == SENTINEL_ALARM_NORMAL);
    sample.vibration_rms_mg = 2500U;
    state = sentinel_alarm_update(state, &sample, &config);
    CHECK(state == SENTINEL_ALARM_CRITICAL);
    sample.vibration_rms_mg = 2400U;
    CHECK(sentinel_alarm_update(state, &sample, &config) == SENTINEL_ALARM_CRITICAL);
    sample.vibration_rms_mg = 2399U;
    state = sentinel_alarm_update(state, &sample, &config);
    CHECK(state == SENTINEL_ALARM_WARNING);
    sample.vibration_rms_mg = 1450U;
    CHECK(sentinel_alarm_update(state, &sample, &config) == SENTINEL_ALARM_WARNING);
    sample.vibration_rms_mg = 1399U;
    state = sentinel_alarm_update(state, &sample, &config);
    CHECK(state == SENTINEL_ALARM_NORMAL);
    sample.valid = false;
    CHECK(sentinel_alarm_update(state, &sample, &config) == SENTINEL_ALARM_SENSOR_FAULT);
    sample = sample_with_vibration(3200U);
    CHECK(sentinel_alarm_update(SENTINEL_ALARM_SENSOR_FAULT, &sample, &config) == SENTINEL_ALARM_CRITICAL);
    sample.vibration_rms_mg = 500U;
    CHECK(sentinel_alarm_update(SENTINEL_ALARM_NORMAL, &sample, NULL) == SENTINEL_ALARM_SENSOR_FAULT);

    sample = sample_with_vibration(2500U);
    CHECK(sentinel_alarm_update(SENTINEL_ALARM_NORMAL, &sample, &config) == SENTINEL_ALARM_CRITICAL);
    sample.vibration_rms_mg = 500U;
    CHECK(sentinel_alarm_update(SENTINEL_ALARM_CRITICAL, &sample, &config) == SENTINEL_ALARM_NORMAL);
    sample.vibration_rms_mg = 1750U;
    CHECK(sentinel_alarm_update(SENTINEL_ALARM_SENSOR_FAULT, &sample, &config) == SENTINEL_ALARM_WARNING);
    sample.valid = false;
    CHECK(sentinel_alarm_update(SENTINEL_ALARM_WARNING, &sample, &config) == SENTINEL_ALARM_SENSOR_FAULT);
    CHECK(sentinel_alarm_update(SENTINEL_ALARM_SENSOR_FAULT, &sample, &config) == SENTINEL_ALARM_SENSOR_FAULT);
    sample = sample_with_vibration(500U);
    CHECK(sentinel_alarm_update(SENTINEL_ALARM_SENSOR_FAULT, &sample, &config) == SENTINEL_ALARM_NORMAL);
}

static void test_connection_state_machine(void)
{
    sentinel_link_state_t state = SENTINEL_LINK_IDLE;

    CHECK(sentinel_link_apply(&state, SENTINEL_LINK_EVT_CONNECTED) != 0);
    CHECK(state == SENTINEL_LINK_IDLE);
    CHECK(sentinel_link_apply(&state, SENTINEL_LINK_EVT_START_SCAN) == 0);
    CHECK(state == SENTINEL_LINK_SCANNING);
    CHECK(sentinel_link_apply(&state, SENTINEL_LINK_EVT_CONNECT_REQUESTED) == 0);
    CHECK(sentinel_link_apply(&state, SENTINEL_LINK_EVT_CONNECTED) == 0);
    CHECK(sentinel_link_apply(&state, SENTINEL_LINK_EVT_DISCOVERY_STARTED) == 0);
    CHECK(sentinel_link_apply(&state, SENTINEL_LINK_EVT_DISCOVERY_COMPLETE) == 0);
    CHECK(sentinel_link_apply(&state, SENTINEL_LINK_EVT_SUBSCRIPTIONS_COMPLETE) == 0);
    CHECK(state == SENTINEL_LINK_MONITORING);
    CHECK(sentinel_link_apply(&state, SENTINEL_LINK_EVT_DISCONNECTED) == 0);
    CHECK(state == SENTINEL_LINK_RETRY_WAIT);
    CHECK(sentinel_link_apply(&state, SENTINEL_LINK_EVT_RETRY) == 0);
    CHECK(state == SENTINEL_LINK_SCANNING);
}

int main(void)
{
    test_wire_encoding();
    test_configuration_boundaries_and_roundtrip();
    test_sensor_validation_and_profiles();
    test_alarm_transitions_and_hysteresis();
    test_connection_state_machine();

    (void)printf("Sentinel-BLE host tests: %u assertions, %u failures\n",
                 tests_run, assertions_failed);
    return assertions_failed == 0U ? 0 : 1;
}
