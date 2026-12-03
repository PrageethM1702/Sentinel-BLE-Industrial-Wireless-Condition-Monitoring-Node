#include "gatt_service.h"

#include <string.h>

#include <zephyr/bluetooth/gatt.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "app_state.h"
#include "sentinel/ble_uuid.h"
#include "sentinel/protocol.h"

LOG_MODULE_REGISTER(sentinel_gatt, LOG_LEVEL_INF);

enum value_id {
    VALUE_TEMPERATURE,
    VALUE_HUMIDITY,
    VALUE_VIBRATION,
    VALUE_STATUS,
    VALUE_BATTERY_SIM,
    VALUE_WARNING_ALARM,
    VALUE_CRITICAL_ALARM,
    VALUE_INTERVAL,
    VALUE_WARNING_THRESHOLD,
    VALUE_CRITICAL_THRESHOLD,
    VALUE_FIRMWARE_VERSION,
    VALUE_UPTIME
};

static enum value_id value_temperature = VALUE_TEMPERATURE;
static enum value_id value_humidity = VALUE_HUMIDITY;
static enum value_id value_vibration = VALUE_VIBRATION;
static enum value_id value_status = VALUE_STATUS;
static enum value_id value_battery = VALUE_BATTERY_SIM;
static enum value_id value_warning_alarm = VALUE_WARNING_ALARM;
static enum value_id value_critical_alarm = VALUE_CRITICAL_ALARM;
static enum value_id value_interval = VALUE_INTERVAL;
static enum value_id value_warning_threshold = VALUE_WARNING_THRESHOLD;
static enum value_id value_critical_threshold = VALUE_CRITICAL_THRESHOLD;
static enum value_id value_firmware_version = VALUE_FIRMWARE_VERSION;
static enum value_id value_uptime = VALUE_UPTIME;
static const char firmware_version[] = "1.0.0";

static ssize_t read_value(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                          void *buf, uint16_t len, uint16_t offset)
{
    const enum value_id id = *(const enum value_id *)attr->user_data;
    sentinel_config_t config;
    sentinel_sample_t sample;
    sentinel_alarm_state_t alarm;
    uint8_t encoded[4];
    uint8_t scalar;
    uint16_t scalar16;

    sentinel_state_snapshot(&config, &sample, &alarm);
    switch (id) {
    case VALUE_TEMPERATURE:
        if (!sample.valid) return BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
        sentinel_encode_i16_le(sample.temperature_centi_c, encoded);
        return bt_gatt_attr_read(conn, attr, buf, len, offset, encoded, 2U);
    case VALUE_HUMIDITY:
        if (!sample.valid) return BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
        sentinel_encode_u16_le(sample.humidity_centi_pct, encoded);
        return bt_gatt_attr_read(conn, attr, buf, len, offset, encoded, 2U);
    case VALUE_VIBRATION:
        if (!sample.valid) return BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
        sentinel_encode_u16_le(sample.vibration_rms_mg, encoded);
        return bt_gatt_attr_read(conn, attr, buf, len, offset, encoded, 2U);
    case VALUE_STATUS:
        scalar = (uint8_t)alarm;
        return bt_gatt_attr_read(conn, attr, buf, len, offset, &scalar, sizeof(scalar));
    case VALUE_BATTERY_SIM:
        scalar = sample.simulated_battery_pct;
        return bt_gatt_attr_read(conn, attr, buf, len, offset, &scalar, sizeof(scalar));
    case VALUE_WARNING_ALARM:
        scalar = (alarm == SENTINEL_ALARM_WARNING || alarm == SENTINEL_ALARM_CRITICAL) ? 1U : 0U;
        return bt_gatt_attr_read(conn, attr, buf, len, offset, &scalar, sizeof(scalar));
    case VALUE_CRITICAL_ALARM:
        scalar = alarm == SENTINEL_ALARM_CRITICAL ? 1U : 0U;
        return bt_gatt_attr_read(conn, attr, buf, len, offset, &scalar, sizeof(scalar));
    case VALUE_INTERVAL:
        scalar16 = config.interval_ms;
        sentinel_encode_u16_le(scalar16, encoded);
        return bt_gatt_attr_read(conn, attr, buf, len, offset, encoded, 2U);
    case VALUE_WARNING_THRESHOLD:
        scalar16 = config.warning_threshold_mg;
        sentinel_encode_u16_le(scalar16, encoded);
        return bt_gatt_attr_read(conn, attr, buf, len, offset, encoded, 2U);
    case VALUE_CRITICAL_THRESHOLD:
        scalar16 = config.critical_threshold_mg;
        sentinel_encode_u16_le(scalar16, encoded);
        return bt_gatt_attr_read(conn, attr, buf, len, offset, encoded, 2U);
    case VALUE_FIRMWARE_VERSION:
        return bt_gatt_attr_read(conn, attr, buf, len, offset,
                                 firmware_version, sizeof(firmware_version) - 1U);
    case VALUE_UPTIME:
        sentinel_encode_u32_le((uint32_t)(k_uptime_get() / 1000), encoded);
        return bt_gatt_attr_read(conn, attr, buf, len, offset, encoded, 4U);
    default:
        return BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
    }
}

static ssize_t write_config(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                            const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
    const enum value_id id = *(const enum value_id *)attr->user_data;
    const uint8_t *bytes = buf;
    uint8_t setting_id;
    uint16_t value;
    int rc;

    ARG_UNUSED(conn);
    ARG_UNUSED(flags);
    if (offset != 0U) return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
    if (buf == NULL || len != 2U) return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    value = sentinel_decode_u16_le(bytes);

    switch (id) {
    case VALUE_INTERVAL: setting_id = SENTINEL_SETTING_INTERVAL; break;
    case VALUE_WARNING_THRESHOLD: setting_id = SENTINEL_SETTING_WARNING; break;
    case VALUE_CRITICAL_THRESHOLD: setting_id = SENTINEL_SETTING_CRITICAL; break;
    default: return BT_GATT_ERR(BT_ATT_ERR_WRITE_NOT_PERMITTED);
    }
    rc = sentinel_state_update_config(setting_id, value);
    if (rc != 0) {
        LOG_WRN("rejected configuration write id=%u value=%u", setting_id, value);
        return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
    }
    return len;
}

static void ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
    ARG_UNUSED(attr);
    LOG_INF("notification subscription %s", value == BT_GATT_CCC_NOTIFY ? "enabled" : "disabled");
}

BT_GATT_SERVICE_DEFINE(sentinel_service,
    BT_GATT_PRIMARY_SERVICE(SENTINEL_UUID_SERVICE),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_TEMPERATURE,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ,
        read_value, NULL, &value_temperature),
    BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_HUMIDITY,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ,
        read_value, NULL, &value_humidity),
    BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_VIBRATION,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ,
        read_value, NULL, &value_vibration),
    BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_STATUS,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ,
        read_value, NULL, &value_status),
    BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_BATTERY_SIM,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ,
        read_value, NULL, &value_battery),
    BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_WARNING_ALARM,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ,
        read_value, NULL, &value_warning_alarm),
    BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_CRITICAL_ALARM,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ,
        read_value, NULL, &value_critical_alarm),
    BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_INTERVAL,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
        read_value, write_config, &value_interval),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_WARNING_THRESHOLD,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
        read_value, write_config, &value_warning_threshold),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_CRITICAL_THRESHOLD,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
        read_value, write_config, &value_critical_threshold),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_FIRMWARE_VERSION,
        BT_GATT_CHRC_READ, BT_GATT_PERM_READ,
        read_value, NULL, &value_firmware_version),
    BT_GATT_CHARACTERISTIC(SENTINEL_UUID_UPTIME,
        BT_GATT_CHRC_READ, BT_GATT_PERM_READ,
        read_value, NULL, &value_uptime),
);

static int notify_uuid(const struct bt_uuid *uuid, const void *data, uint16_t len)
{
    int rc = bt_gatt_notify_uuid(NULL, uuid, sentinel_service.attrs, data, len);
    return rc == -ENOTCONN ? 0 : rc;
}

int sentinel_gatt_notify_sample(const sentinel_sample_t *sample)
{
    uint8_t encoded[4];
    int first_error = 0;
    int rc;

    if (sample == NULL || !sample->valid) return -EINVAL;
    sentinel_encode_i16_le(sample->temperature_centi_c, encoded);
    rc = notify_uuid(SENTINEL_UUID_TEMPERATURE, encoded, 2U);
    if (rc != 0 && first_error == 0) first_error = rc;
    sentinel_encode_u16_le(sample->humidity_centi_pct, encoded);
    rc = notify_uuid(SENTINEL_UUID_HUMIDITY, encoded, 2U);
    if (rc != 0 && first_error == 0) first_error = rc;
    sentinel_encode_u16_le(sample->vibration_rms_mg, encoded);
    rc = notify_uuid(SENTINEL_UUID_VIBRATION, encoded, 2U);
    if (rc != 0 && first_error == 0) first_error = rc;
    encoded[0] = sample->simulated_battery_pct;
    rc = notify_uuid(SENTINEL_UUID_BATTERY_SIM, encoded, 1U);
    if (rc != 0 && first_error == 0) first_error = rc;
    return first_error;
}

int sentinel_gatt_notify_alarm_state(sentinel_alarm_state_t alarm)
{
    const uint8_t status = (uint8_t)alarm;
    const uint8_t warning = (alarm == SENTINEL_ALARM_WARNING ||
                             alarm == SENTINEL_ALARM_CRITICAL) ? 1U : 0U;
    const uint8_t critical = alarm == SENTINEL_ALARM_CRITICAL ? 1U : 0U;
    int first_error = 0;
    int rc;

    rc = notify_uuid(SENTINEL_UUID_STATUS, &status, sizeof(status));
    if (rc != 0 && first_error == 0) first_error = rc;
    rc = notify_uuid(SENTINEL_UUID_WARNING_ALARM, &warning, sizeof(warning));
    if (rc != 0 && first_error == 0) first_error = rc;
    rc = notify_uuid(SENTINEL_UUID_CRITICAL_ALARM, &critical, sizeof(critical));
    if (rc != 0 && first_error == 0) first_error = rc;
    return first_error;
}

void sentinel_gatt_service_connected(struct bt_conn *conn)
{
    ARG_UNUSED(conn);
}

void sentinel_gatt_service_disconnected(struct bt_conn *conn)
{
    ARG_UNUSED(conn);
}
