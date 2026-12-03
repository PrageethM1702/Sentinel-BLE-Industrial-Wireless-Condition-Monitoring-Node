#include "sensor_nrf52840.h"

#include <errno.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>

#include "sentinel/types.h"

#define VIBRATION_SAMPLE_COUNT 256U
#define VIBRATION_SAMPLE_INTERVAL_US 25U
#define ADXL1002_SENSITIVITY_UV_PER_G CONFIG_SENTINEL_ADXL1002_SENSITIVITY_UV_PER_G

static const struct device *const sht45 = DEVICE_DT_GET(DT_NODELABEL(sht45));
static const struct adc_dt_spec vibration_adc = ADC_DT_SPEC_GET(DT_PATH(zephyr_user));

static int16_t vibration_samples[VIBRATION_SAMPLE_COUNT];
static int adc_setup_status = -ENODEV;
static const struct adc_sequence_options vibration_options = {
	.interval_us = VIBRATION_SAMPLE_INTERVAL_US,
	.extra_samplings = VIBRATION_SAMPLE_COUNT - 1U,
};

static uint32_t integer_sqrt_u64(uint64_t value)
{
	uint64_t result = 0U;
	uint64_t bit = UINT64_C(1) << 62;

	while (bit > value) {
		bit >>= 2;
	}
	while (bit != 0U) {
		if (value >= result + bit) {
			value -= result + bit;
			result = (result >> 1) + bit;
		} else {
			result >>= 1;
		}
		bit >>= 2;
	}
	return (uint32_t)result;
}

static int read_vibration_rms_mg(uint16_t *rms_mg)
{
	struct adc_sequence sequence = {0};
	int32_t millivolts[VIBRATION_SAMPLE_COUNT];
	int64_t sum_mv = 0;
	int64_t mean_mv;
	uint64_t sum_squares_mv2 = 0U;
	uint32_t rms_mv;
	uint64_t result_mg;
	int rc;

	if (rms_mg == NULL || ADXL1002_SENSITIVITY_UV_PER_G <= 0) {
		return -EINVAL;
	}
	if (!adc_is_ready_dt(&vibration_adc)) {
		return -ENODEV;
	}
	rc = adc_sequence_init_dt(&vibration_adc, &sequence);
	if (rc != 0) {
		return rc;
	}
	sequence.buffer = vibration_samples;
	sequence.buffer_size = sizeof(vibration_samples);
	sequence.options = &vibration_options;
	rc = adc_read_dt(&vibration_adc, &sequence);
	if (rc != 0) {
		return rc;
	}

	for (size_t i = 0U; i < ARRAY_SIZE(vibration_samples); ++i) {
		millivolts[i] = vibration_samples[i];
		rc = adc_raw_to_millivolts_dt(&vibration_adc, &millivolts[i]);
		if (rc != 0) {
			return rc;
		}
		sum_mv += millivolts[i];
	}
	mean_mv = sum_mv / (int64_t)ARRAY_SIZE(vibration_samples);
	for (size_t i = 0U; i < ARRAY_SIZE(vibration_samples); ++i) {
		int64_t centered_mv = (int64_t)millivolts[i] - mean_mv;
		sum_squares_mv2 += (uint64_t)(centered_mv * centered_mv);
	}
	rms_mv = integer_sqrt_u64(sum_squares_mv2 / ARRAY_SIZE(vibration_samples));
	/* ADXL1002 sensitivity is expressed in microvolts/g; output is milligravity. */
	result_mg = ((uint64_t)rms_mv * UINT64_C(1000000)) /
		(uint32_t)ADXL1002_SENSITIVITY_UV_PER_G;
	if (result_mg > UINT16_MAX) {
		return -ERANGE;
	}
	*rms_mg = (uint16_t)result_mg;
	return 0;
}

int sentinel_sensor_nrf52840_init(sentinel_sensor_t *sensor)
{
	if (sensor == NULL) {
		return -EINVAL;
	}
	sensor->read = sentinel_sensor_nrf52840_read;
	sensor->context = NULL;
	if (adc_is_ready_dt(&vibration_adc)) {
		adc_setup_status = adc_channel_setup_dt(&vibration_adc);
	}
	/* A missing or unready sensor becomes SENSOR_FAULT; BLE can still start. */
	return 0;
}

int sentinel_sensor_nrf52840_read(void *context, sentinel_sample_t *sample)
{
	struct sensor_value temperature;
	struct sensor_value humidity;
	uint16_t vibration_mg;
	int32_t temperature_centi_c;
	int32_t humidity_centi_pct;
	int rc;

	ARG_UNUSED(context);
	if (sample == NULL) {
		return -EINVAL;
	}
	memset(sample, 0, sizeof(*sample));
	if (!device_is_ready(sht45) || adc_setup_status != 0) {
		return -ENODEV;
	}
	rc = sensor_sample_fetch_chan(sht45, SENSOR_CHAN_ALL);
	if (rc != 0) {
		return rc;
	}
	rc = sensor_channel_get(sht45, SENSOR_CHAN_AMBIENT_TEMP, &temperature);
	if (rc != 0) {
		return rc;
	}
	rc = sensor_channel_get(sht45, SENSOR_CHAN_HUMIDITY, &humidity);
	if (rc != 0) {
		return rc;
	}
	rc = read_vibration_rms_mg(&vibration_mg);
	if (rc != 0) {
		return rc;
	}

	/* sensor_value stores a signed integer and a signed micro-unit fraction. */
	temperature_centi_c = temperature.val1 * 100 + temperature.val2 / 10000;
	humidity_centi_pct = humidity.val1 * 100 + humidity.val2 / 10000;
	if (temperature_centi_c < -4000 || temperature_centi_c > 12500 ||
	    humidity_centi_pct < 0 || humidity_centi_pct > 10000) {
		return -ERANGE;
	}
	sample->temperature_centi_c = (int16_t)temperature_centi_c;
	sample->humidity_centi_pct = (uint16_t)humidity_centi_pct;
	sample->vibration_rms_mg = vibration_mg;
	sample->simulated_battery_pct = 95U;
	sample->valid = true;
	return sentinel_sample_validate(sample) == 0 ? 0 : -ERANGE;
}
