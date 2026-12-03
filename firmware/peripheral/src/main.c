#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/printk.h>

#include "app_state.h"
#include "gatt_service.h"
#include "settings_store.h"
#include "sentinel/alarm.h"
#include "sentinel/config.h"
#include "sentinel/sensor.h"
#if defined(CONFIG_SENTINEL_SENSOR_BACKEND_NRF52840)
#include "sensor_nrf52840.h"
#else
#include "sentinel/sensor_sim.h"
#endif

LOG_MODULE_REGISTER(sentinel_peripheral, LOG_LEVEL_INF);

#if !defined(CONFIG_SENTINEL_SENSOR_BACKEND_NRF52840)
static sentinel_sensor_sim_t sensor_sim;
#define SENSOR_SOURCE_NAME "simulated"
#else
#define SENSOR_SOURCE_NAME "SHT45+ADXL1002"
#endif
static sentinel_sensor_t sensor;

static const uint8_t service_uuid_bytes[] = {
    BT_UUID_128_ENCODE(0x7f510000, 0x1b15, 0x4aee, 0x9a22, 0x5e7f5c01a001ULL)
};

static const struct bt_data advertising_data[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    BT_DATA(BT_DATA_UUID128_ALL, service_uuid_bytes, sizeof(service_uuid_bytes))
};

static const struct bt_data scan_response_data[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1U)
};

#if !defined(CONFIG_SENTINEL_SENSOR_BACKEND_NRF52840)
static sentinel_sensor_profile_t configured_profile(void)
{
    switch (CONFIG_SENTINEL_SIM_PROFILE) {
    case 0: return SENTINEL_PROFILE_NORMAL;
    case 1: return SENTINEL_PROFILE_WARNING;
    case 2: return SENTINEL_PROFILE_CRITICAL;
    case 3: return SENTINEL_PROFILE_SENSOR_FAULT;
    case 4: return SENTINEL_PROFILE_SEQUENCE;
    default: return SENTINEL_PROFILE_NORMAL;
    }
}
#endif

static void connected(struct bt_conn *conn, uint8_t err)
{
    if (err != 0U) {
        LOG_WRN("BLE connection failed (0x%02x)", err);
        return;
    }
    LOG_INF("BLE central connected");
    sentinel_gatt_service_connected(conn);
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    LOG_INF("BLE central disconnected (reason=0x%02x); advertising resumes", reason);
    sentinel_gatt_service_disconnected(conn);
    (void)bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, advertising_data,
                          ARRAY_SIZE(advertising_data), scan_response_data,
                          ARRAY_SIZE(scan_response_data));
}

BT_CONN_CB_DEFINE(connection_callbacks) = {
    .connected = connected,
    .disconnected = disconnected
};

int main(void)
{
    sentinel_config_t config;
    sentinel_sample_t sample;
    sentinel_alarm_state_t alarm;
    bool alarm_changed;
    int rc;

    sentinel_config_defaults(&config);
    rc = sentinel_settings_load(&config);
    if (rc != 0) {
        LOG_WRN("using safe default configuration");
    }
    sentinel_state_init(&config);
#if defined(CONFIG_SENTINEL_SENSOR_BACKEND_NRF52840)
    rc = sentinel_sensor_nrf52840_init(&sensor);
    if (rc != 0) {
        LOG_ERR("hardware sensor backend initialization failed (%d)", rc);
        return 0;
    }
#else
    sentinel_sensor_sim_init(&sensor_sim, configured_profile());
    sensor.read = sentinel_sensor_sim_read;
    sensor.context = &sensor_sim;
#endif

    printk("SENTINEL-BLE peripheral fw=%s protocol=v%u sensor_backend=%s battery_estimate=simulated\n",
           "1.0.0", SENTINEL_PROTOCOL_VERSION, SENSOR_SOURCE_NAME);
    rc = bt_enable(NULL);
    if (rc != 0) {
        LOG_ERR("Bluetooth initialization failed (%d)", rc);
        return 0;
    }
    rc = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, advertising_data,
                         ARRAY_SIZE(advertising_data), scan_response_data,
                         ARRAY_SIZE(scan_response_data));
    if (rc != 0) {
        LOG_ERR("BLE advertising start failed (%d)", rc);
        return 0;
    }
    LOG_INF("advertising as %s with Sentinel service UUID", CONFIG_BT_DEVICE_NAME);

    for (;;) {
        rc = sensor.read(sensor.context, &sample);
        if (rc != 0 || sentinel_sample_validate(&sample) != 0) {
            sample.valid = false;
            LOG_ERR("sensor backend returned invalid data");
        }
        alarm_changed = sentinel_state_process_sample(&sample);
        sentinel_state_snapshot(&config, NULL, &alarm);

        if (sample.valid) {
            LOG_INF("%s telemetry temp=%d.%02d C humidity=%u.%02u %%RH vibration=%u mg battery_estimate=%u%%",
                    SENSOR_SOURCE_NAME,
                    sample.temperature_centi_c / 100,
                    sample.temperature_centi_c < 0 ? -(sample.temperature_centi_c % 100) : sample.temperature_centi_c % 100,
                    sample.humidity_centi_pct / 100U,
                    sample.humidity_centi_pct % 100U,
                    sample.vibration_rms_mg,
                    sample.simulated_battery_pct);
        } else {
            LOG_WRN("%s sensor backend returned invalid data", SENSOR_SOURCE_NAME);
        }
        if (alarm_changed) {
            LOG_WRN("alarm state transition: %s", sentinel_alarm_name(alarm));
        }
        if (sample.valid) {
            rc = sentinel_gatt_notify_sample(&sample);
            if (rc != 0) LOG_DBG("telemetry notify returned %d", rc);
        }
        rc = sentinel_gatt_notify_alarm_state(alarm);
        if (rc != 0) LOG_DBG("alarm notify returned %d", rc);
        k_sleep(K_MSEC(config.interval_ms));
    }
    return 0;
}
