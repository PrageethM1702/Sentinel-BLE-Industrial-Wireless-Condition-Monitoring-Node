#include <errno.h>
#include <string.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net_buf.h>

#include "sentinel/alarm.h"
#include "sentinel/ble_uuid.h"
#include "sentinel/config.h"
#include "sentinel/link_state.h"
#include "sentinel/protocol.h"
#include "sentinel/types.h"

LOG_MODULE_REGISTER(sentinel_central, LOG_LEVEL_INF);

enum characteristic_id {
    CHAR_TEMPERATURE,
    CHAR_HUMIDITY,
    CHAR_VIBRATION,
    CHAR_STATUS,
    CHAR_BATTERY_SIM,
    CHAR_WARNING_ALARM,
    CHAR_CRITICAL_ALARM,
    CHAR_INTERVAL,
    CHAR_WARNING_THRESHOLD,
    CHAR_CRITICAL_THRESHOLD,
    CHAR_FIRMWARE_VERSION,
    CHAR_UPTIME,
    CHAR_COUNT
};

enum flow_stage {
    FLOW_IDLE,
    FLOW_READ,
    FLOW_SUBSCRIBE,
    FLOW_WRITE,
    FLOW_DONE
};

struct characteristic_handle {
    uint16_t declaration;
    uint16_t value;
    uint16_t ccc;
};

static const struct bt_uuid *const characteristic_uuids[CHAR_COUNT] = {
    SENTINEL_UUID_TEMPERATURE,
    SENTINEL_UUID_HUMIDITY,
    SENTINEL_UUID_VIBRATION,
    SENTINEL_UUID_STATUS,
    SENTINEL_UUID_BATTERY_SIM,
    SENTINEL_UUID_WARNING_ALARM,
    SENTINEL_UUID_CRITICAL_ALARM,
    SENTINEL_UUID_INTERVAL,
    SENTINEL_UUID_WARNING_THRESHOLD,
    SENTINEL_UUID_CRITICAL_THRESHOLD,
    SENTINEL_UUID_FIRMWARE_VERSION,
    SENTINEL_UUID_UPTIME
};

static const enum characteristic_id read_order[] = {
    CHAR_TEMPERATURE, CHAR_HUMIDITY, CHAR_VIBRATION, CHAR_STATUS,
    CHAR_BATTERY_SIM, CHAR_WARNING_ALARM, CHAR_CRITICAL_ALARM,
    CHAR_INTERVAL, CHAR_WARNING_THRESHOLD, CHAR_CRITICAL_THRESHOLD,
    CHAR_FIRMWARE_VERSION, CHAR_UPTIME
};
static const enum characteristic_id notification_order[] = {
    CHAR_TEMPERATURE, CHAR_HUMIDITY, CHAR_VIBRATION, CHAR_STATUS,
    CHAR_BATTERY_SIM, CHAR_WARNING_ALARM, CHAR_CRITICAL_ALARM
};
static const enum characteristic_id write_order[] = {
    CHAR_INTERVAL, CHAR_WARNING_THRESHOLD, CHAR_CRITICAL_THRESHOLD
};
static const uint16_t requested_values[] = { 1000U, 1400U, 2400U };

static struct characteristic_handle characteristics[CHAR_COUNT];
static struct bt_conn *default_conn;
static struct bt_gatt_discover_params discover_params;
static struct bt_gatt_read_params read_params;
static struct bt_gatt_write_params write_params;
static struct bt_gatt_subscribe_params subscribe_params[ARRAY_SIZE(notification_order)];
static struct bt_gatt_discover_params ccc_discover_params;
static struct k_work_delayable reconnect_work;
static struct k_work_delayable progress_work;
static sentinel_link_state_t link_state = SENTINEL_LINK_IDLE;
static enum flow_stage current_flow = FLOW_IDLE;
static enum characteristic_id active_read_id;
static enum characteristic_id active_write_id;
static uint16_t service_start_handle;
static uint16_t service_end_handle;
static size_t read_cursor;
static size_t notification_cursor;
static size_t write_cursor;
static uint8_t write_buffers[ARRAY_SIZE(write_order)][2];

static void progress_handler(struct k_work *work);
static void reconnect_handler(struct k_work *work);
static void start_scan(void);
static void schedule_progress(void)
{
    (void)k_work_reschedule(&progress_work, K_MSEC(10));
}

static int transition(sentinel_link_event_t event)
{
    int rc = sentinel_link_apply(&link_state, event);
    if (rc != 0) {
        LOG_WRN("ignored illegal link state event=%u state=%u", event, link_state);
    }
    return rc;
}

static const char *characteristic_name(enum characteristic_id id)
{
    static const char *const names[CHAR_COUNT] = {
        "temperature", "humidity", "vibration_rms", "device_status",
        "battery_estimate_simulated", "warning_alarm", "critical_alarm",
        "measurement_interval", "warning_threshold", "critical_threshold",
        "firmware_version", "uptime"
    };
    return id < CHAR_COUNT ? names[id] : "unknown";
}

static const char *alarm_name(uint8_t state)
{
    switch (state) {
    case SENTINEL_ALARM_NORMAL: return "NORMAL";
    case SENTINEL_ALARM_WARNING: return "WARNING";
    case SENTINEL_ALARM_CRITICAL: return "CRITICAL";
    case SENTINEL_ALARM_SENSOR_FAULT: return "SENSOR_FAULT";
    default: return "INVALID";
    }
}

static void decode_and_log(enum characteristic_id id, const void *data, uint16_t length,
                           const char *source)
{
    const uint8_t *bytes = data;
    uint16_t u16;
    int16_t i16;
    uint8_t active;

    if (data == NULL) {
        LOG_WRN("%s %s returned no payload", source, characteristic_name(id));
        return;
    }
    switch (id) {
    case CHAR_TEMPERATURE:
        if (length != 2U) break;
        i16 = sentinel_decode_i16_le(bytes);
        LOG_INF("%s temperature=%d.%02d C (simulated)", source, i16 / 100,
                i16 < 0 ? -(i16 % 100) : i16 % 100);
        return;
    case CHAR_HUMIDITY:
        if (length != 2U) break;
        u16 = sentinel_decode_u16_le(bytes);
        LOG_INF("%s humidity=%u.%02u %%RH (simulated)", source, u16 / 100U, u16 % 100U);
        return;
    case CHAR_VIBRATION:
        if (length != 2U) break;
        LOG_INF("%s vibration_rms=%u mg (simulated)", source, sentinel_decode_u16_le(bytes));
        return;
    case CHAR_STATUS:
        if (length != 1U || bytes[0] > SENTINEL_ALARM_SENSOR_FAULT) break;
        LOG_INF("%s device_status=%s", source, alarm_name(bytes[0]));
        return;
    case CHAR_BATTERY_SIM:
        if (length != 1U || bytes[0] > 100U) break;
        LOG_INF("%s battery_estimate=%u%% (simulated)", source, bytes[0]);
        return;
    case CHAR_WARNING_ALARM:
    case CHAR_CRITICAL_ALARM:
        if (sentinel_decode_alarm(bytes, length, &active) != 0) break;
        LOG_WRN("%s %s=%s", source, characteristic_name(id), active ? "ACTIVE" : "clear");
        return;
    case CHAR_INTERVAL:
        if (length != 2U) break;
        LOG_INF("%s measurement_interval=%u ms", source, sentinel_decode_u16_le(bytes));
        return;
    case CHAR_WARNING_THRESHOLD:
        if (length != 2U) break;
        LOG_INF("%s warning_threshold=%u mg", source, sentinel_decode_u16_le(bytes));
        return;
    case CHAR_CRITICAL_THRESHOLD:
        if (length != 2U) break;
        LOG_INF("%s critical_threshold=%u mg", source, sentinel_decode_u16_le(bytes));
        return;
    case CHAR_FIRMWARE_VERSION:
        LOG_INF("%s firmware_version=%.*s", source, length, (const char *)data);
        return;
    case CHAR_UPTIME:
        if (length != 4U) break;
        LOG_INF("%s uptime=%u s", source, (unsigned int)sentinel_decode_u32_le(bytes));
        return;
    default:
        break;
    }
    LOG_WRN("%s %s unexpected payload length or value (%u bytes)", source,
            characteristic_name(id), length);
}

static uint8_t read_complete(struct bt_conn *conn, uint8_t err,
                             struct bt_gatt_read_params *params,
                             const void *data, uint16_t length)
{
    ARG_UNUSED(conn);
    ARG_UNUSED(params);
    if (err != 0U) {
        LOG_WRN("initial read of %s failed (ATT 0x%02x)", characteristic_name(active_read_id), err);
    } else if (data != NULL) {
        decode_and_log(active_read_id, data, length, "initial");
    }
    schedule_progress();
    return BT_GATT_ITER_STOP;
}

static uint8_t notification_received(struct bt_conn *conn,
                                     struct bt_gatt_subscribe_params *params,
                                     const void *data, uint16_t length)
{
    size_t i;
    ARG_UNUSED(conn);

    if (data == NULL) {
        LOG_WRN("notification subscription removed for handle %u", params->value_handle);
        params->value_handle = 0U;
        return BT_GATT_ITER_STOP;
    }
    for (i = 0U; i < ARRAY_SIZE(notification_order); ++i) {
        enum characteristic_id id = notification_order[i];
        if (characteristics[id].value == params->value_handle) {
            decode_and_log(id, data, length, "notify");
            return BT_GATT_ITER_CONTINUE;
        }
    }
    LOG_WRN("notification received on unexpected handle %u", params->value_handle);
    return BT_GATT_ITER_CONTINUE;
}

static void write_complete(struct bt_conn *conn, uint8_t err,
                           struct bt_gatt_write_params *params)
{
    size_t idx = write_cursor == 0U ? 0U : write_cursor - 1U;
    ARG_UNUSED(conn);
    ARG_UNUSED(params);

    if (err != 0U) {
        LOG_WRN("configuration write %s failed (ATT 0x%02x)",
                characteristic_name(active_write_id), err);
    } else {
        LOG_INF("configuration acknowledged: %s=%u", characteristic_name(active_write_id),
                requested_values[idx]);
    }
    schedule_progress();
}

static void subscribe_complete(struct bt_conn *conn, uint8_t err,
                               struct bt_gatt_subscribe_params *params)
{
    enum characteristic_id id = notification_order[notification_cursor];
    ARG_UNUSED(conn);
    ARG_UNUSED(params);

    if (err != 0U) {
        LOG_WRN("notification subscription failed for %s (ATT 0x%02x)",
                characteristic_name(id), err);
    } else {
        LOG_INF("subscribed to %s notifications", characteristic_name(id));
    }
    notification_cursor++;
    schedule_progress();
}

static void start_subscription(enum characteristic_id id, uint16_t ccc_handle)
{
    size_t idx = notification_cursor;
    struct bt_gatt_subscribe_params *params = &subscribe_params[idx];
    int rc;

    if (ccc_handle == 0U) {
        LOG_WRN("CCC descriptor missing for %s; notification not subscribed", characteristic_name(id));
        notification_cursor++;
        schedule_progress();
        return;
    }
    memset(params, 0, sizeof(*params));
    params->notify = notification_received;
    params->subscribe = subscribe_complete;
    params->value = BT_GATT_CCC_NOTIFY;
    params->value_handle = characteristics[id].value;
    params->ccc_handle = ccc_handle;
    rc = bt_gatt_subscribe(default_conn, params);
    if (rc != 0) {
        LOG_WRN("subscription request for %s failed (%d)", characteristic_name(id), rc);
        notification_cursor++;
        schedule_progress();
    }
}

static uint8_t ccc_discovered(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                              struct bt_gatt_discover_params *params)
{
    enum characteristic_id id = notification_order[notification_cursor];
    ARG_UNUSED(conn);
    ARG_UNUSED(params);

    if (attr == NULL) {
        start_subscription(id, characteristics[id].ccc);
        return BT_GATT_ITER_STOP;
    }
    characteristics[id].ccc = attr->handle;
    start_subscription(id, attr->handle);
    return BT_GATT_ITER_STOP;
}

static void start_ccc_discovery(enum characteristic_id id)
{
    uint16_t next_declaration = service_end_handle + 1U;
    uint16_t start;
    uint16_t end;
    size_t i;
    int rc;

    if (characteristics[id].value == 0U) {
        LOG_WRN("CCC discovery skipped for missing %s", characteristic_name(id));
        notification_cursor++;
        schedule_progress();
        return;
    }
    for (i = 0U; i < CHAR_COUNT; ++i) {
        if (characteristics[i].declaration > characteristics[id].value &&
            characteristics[i].declaration < next_declaration) {
            next_declaration = characteristics[i].declaration;
        }
    }
    start = characteristics[id].value + 1U;
    end = (uint16_t)(next_declaration - 1U);
    if (start > end) {
        start_subscription(id, 0U);
        return;
    }
    memset(&ccc_discover_params, 0, sizeof(ccc_discover_params));
    ccc_discover_params.uuid = BT_UUID_GATT_CCC;
    ccc_discover_params.func = ccc_discovered;
    ccc_discover_params.start_handle = start;
    ccc_discover_params.end_handle = end;
    ccc_discover_params.type = BT_GATT_DISCOVER_DESCRIPTOR;
    rc = bt_gatt_discover(default_conn, &ccc_discover_params);
    if (rc != 0) {
        LOG_WRN("CCC discovery for %s failed (%d)", characteristic_name(id), rc);
        notification_cursor++;
        schedule_progress();
    }
}

static uint8_t characteristic_discovered(struct bt_conn *conn,
                                          const struct bt_gatt_attr *attr,
                                          struct bt_gatt_discover_params *params)
{
    struct bt_gatt_chrc *characteristic;
    size_t i;
    ARG_UNUSED(conn);
    ARG_UNUSED(params);

    if (attr == NULL) {
        size_t found = 0U;
        for (i = 0U; i < CHAR_COUNT; ++i) {
            if (characteristics[i].value != 0U) {
                found++;
                LOG_INF("GATT characteristic discovered: %s value_handle=%u",
                        characteristic_name((enum characteristic_id)i), characteristics[i].value);
            }
        }
        LOG_INF("GATT characteristic discovery complete (%u of %u found)",
                (unsigned int)found, CHAR_COUNT);
        (void)transition(SENTINEL_LINK_EVT_DISCOVERY_COMPLETE);
        read_cursor = 0U;
        notification_cursor = 0U;
        write_cursor = 0U;
        current_flow = FLOW_READ;
        schedule_progress();
        return BT_GATT_ITER_STOP;
    }

    characteristic = (struct bt_gatt_chrc *)attr->user_data;
    if (characteristic == NULL) {
        return BT_GATT_ITER_CONTINUE;
    }
    for (i = 0U; i < CHAR_COUNT; ++i) {
        if (bt_uuid_cmp(characteristic->uuid, characteristic_uuids[i]) == 0) {
            characteristics[i].declaration = attr->handle;
            characteristics[i].value = characteristic->value_handle;
            break;
        }
    }
    return BT_GATT_ITER_CONTINUE;
}

static uint8_t service_discovered(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                                  struct bt_gatt_discover_params *params)
{
    struct bt_gatt_service_val *service;
    int rc;
    ARG_UNUSED(params);

    if (attr == NULL) {
        LOG_ERR("Sentinel service UUID not found after connection");
        (void)bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
        return BT_GATT_ITER_STOP;
    }
    service = (struct bt_gatt_service_val *)attr->user_data;
    if (service == NULL) {
        LOG_ERR("service discovery returned malformed attribute data");
        (void)bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
        return BT_GATT_ITER_STOP;
    }
    service_start_handle = attr->handle;
    service_end_handle = service->end_handle;
    LOG_INF("Sentinel GATT service discovered: start=%u end=%u",
            service_start_handle, service_end_handle);

    memset(&discover_params, 0, sizeof(discover_params));
    discover_params.func = characteristic_discovered;
    discover_params.start_handle = service_start_handle + 1U;
    discover_params.end_handle = service_end_handle;
    discover_params.type = BT_GATT_DISCOVER_CHARACTERISTIC;
    rc = bt_gatt_discover(conn, &discover_params);
    if (rc != 0) {
        LOG_ERR("characteristic discovery request failed (%d)", rc);
        (void)bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
    }
    return BT_GATT_ITER_STOP;
}

static void start_service_discovery(struct bt_conn *conn)
{
    int rc;

    memset(&discover_params, 0, sizeof(discover_params));
    discover_params.uuid = SENTINEL_UUID_SERVICE;
    discover_params.func = service_discovered;
    discover_params.start_handle = BT_ATT_FIRST_ATTRIBUTE_HANDLE;
    discover_params.end_handle = BT_ATT_LAST_ATTRIBUTE_HANDLE;
    discover_params.type = BT_GATT_DISCOVER_PRIMARY;
    rc = bt_gatt_discover(conn, &discover_params);
    if (rc != 0) {
        LOG_ERR("primary service discovery request failed (%d)", rc);
        (void)bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
    }
}

static void progress_handler(struct k_work *work)
{
    int rc;
    ARG_UNUSED(work);

    if (current_flow == FLOW_READ) {
        if (read_cursor < ARRAY_SIZE(read_order)) {
            enum characteristic_id id = read_order[read_cursor++];
            if (characteristics[id].value == 0U) {
                LOG_WRN("read skipped: %s handle not found", characteristic_name(id));
                schedule_progress();
                return;
            }
            active_read_id = id;
            memset(&read_params, 0, sizeof(read_params));
            read_params.func = read_complete;
            read_params.handle_count = 1U;
            read_params.single.handle = characteristics[id].value;
            read_params.single.offset = 0U;
            rc = bt_gatt_read(default_conn, &read_params);
            if (rc != 0) {
                LOG_WRN("read request for %s failed (%d)", characteristic_name(id), rc);
                schedule_progress();
            }
            return;
        }
        current_flow = FLOW_SUBSCRIBE;
        notification_cursor = 0U;
    }

    if (current_flow == FLOW_SUBSCRIBE) {
        if (notification_cursor < ARRAY_SIZE(notification_order)) {
            start_ccc_discovery(notification_order[notification_cursor]);
            return;
        }
        (void)transition(SENTINEL_LINK_EVT_SUBSCRIPTIONS_COMPLETE);
        LOG_INF("telemetry and alarm notification setup complete");
        current_flow = FLOW_WRITE;
        write_cursor = 0U;
    }

    if (current_flow == FLOW_WRITE) {
        if (write_cursor < ARRAY_SIZE(write_order)) {
            size_t idx = write_cursor++;
            enum characteristic_id id = write_order[idx];
            if (characteristics[id].value == 0U) {
                LOG_WRN("configuration write skipped: %s handle not found", characteristic_name(id));
                schedule_progress();
                return;
            }
            active_write_id = id;
            sentinel_encode_u16_le(requested_values[idx], write_buffers[idx]);
            memset(&write_params, 0, sizeof(write_params));
            write_params.func = write_complete;
            write_params.handle = characteristics[id].value;
            write_params.offset = 0U;
            write_params.data = write_buffers[idx];
            write_params.length = sizeof(write_buffers[idx]);
            rc = bt_gatt_write(default_conn, &write_params);
            if (rc != 0) {
                LOG_WRN("configuration write request for %s failed (%d)",
                        characteristic_name(id), rc);
                schedule_progress();
            }
            return;
        }
        current_flow = FLOW_DONE;
        LOG_INF("configuration write sequence finished");
    }
}

static bool advertising_has_sentinel_service(struct bt_data *data, void *user_data)
{
    bool *found = user_data;
    size_t offset;

    if (data->type != BT_DATA_UUID128_ALL && data->type != BT_DATA_UUID128_SOME) {
        return true;
    }
    if (data->data_len % 16U != 0U) {
        LOG_WRN("malformed 128-bit service UUID advertising data");
        return true;
    }
    for (offset = 0U; offset < data->data_len; offset += 16U) {
        struct bt_uuid_128 parsed;
        if (bt_uuid_create(&parsed.uuid, &data->data[offset], BT_UUID_TYPE_128) &&
            bt_uuid_cmp(&parsed.uuid, SENTINEL_UUID_SERVICE) == 0) {
            *found = true;
            return false;
        }
    }
    return true;
}

static void device_found(const bt_addr_le_t *addr, int8_t rssi, uint8_t adv_type,
                         struct net_buf_simple *advertising)
{
    bool found = false;
    int rc;

    if (link_state != SENTINEL_LINK_SCANNING || addr == NULL || advertising == NULL) return;
    if (adv_type != BT_GAP_ADV_TYPE_ADV_IND && adv_type != BT_GAP_ADV_TYPE_ADV_DIRECT_IND &&
        adv_type != BT_GAP_ADV_TYPE_EXT_ADV && adv_type != BT_GAP_ADV_TYPE_SCAN_RSP) {
        return;
    }
    bt_data_parse(advertising, advertising_has_sentinel_service, &found);
    if (!found) return;

    LOG_INF("Sentinel advertisement found at RSSI %d dBm; connecting", rssi);
    rc = bt_le_scan_stop();
    if (rc != 0 && rc != -EALREADY) {
        LOG_WRN("scan stop returned %d", rc);
    }
    (void)transition(SENTINEL_LINK_EVT_CONNECT_REQUESTED);
    rc = bt_conn_le_create(addr, BT_CONN_LE_CREATE_CONN, BT_LE_CONN_PARAM_DEFAULT, &default_conn);
    if (rc != 0) {
        LOG_WRN("connection request failed (%d)", rc);
        (void)transition(SENTINEL_LINK_EVT_DISCONNECTED);
        (void)k_work_reschedule(&reconnect_work, K_SECONDS(2));
    }
}

static void start_scan(void)
{
    int rc;

    if (link_state == SENTINEL_LINK_IDLE) {
        (void)transition(SENTINEL_LINK_EVT_START_SCAN);
    } else if (link_state == SENTINEL_LINK_RETRY_WAIT) {
        (void)transition(SENTINEL_LINK_EVT_RETRY);
    }
    if (link_state != SENTINEL_LINK_SCANNING) return;

    rc = bt_le_scan_start(BT_LE_SCAN_ACTIVE, device_found);
    if (rc == -EALREADY) {
        LOG_INF("BLE scan is already active");
        return;
    }
    if (rc != 0) {
        LOG_ERR("BLE scan start failed (%d)", rc);
        (void)transition(SENTINEL_LINK_EVT_DISCONNECTED);
        (void)k_work_reschedule(&reconnect_work, K_SECONDS(2));
        return;
    }
    LOG_INF("scanning for Sentinel-BLE service UUID");
}

static void reconnect_handler(struct k_work *work)
{
    ARG_UNUSED(work);
    if (default_conn == NULL) {
        start_scan();
    }
}

static void connected(struct bt_conn *conn, uint8_t err)
{
    if (err != 0U) {
        LOG_WRN("BLE connection failed (0x%02x)", err);
        if (link_state != SENTINEL_LINK_RETRY_WAIT) {
            (void)transition(SENTINEL_LINK_EVT_DISCONNECTED);
        }
        (void)k_work_reschedule(&reconnect_work, K_SECONDS(2));
        return;
    }
    LOG_INF("BLE link established to Sentinel-BLE");
    if (transition(SENTINEL_LINK_EVT_CONNECTED) != 0) return;
    (void)transition(SENTINEL_LINK_EVT_DISCOVERY_STARTED);
    memset(characteristics, 0, sizeof(characteristics));
    current_flow = FLOW_IDLE;
    start_service_discovery(conn);
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    LOG_WRN("BLE link lost (reason=0x%02x); reconnect in 2 s", reason);
    if (link_state != SENTINEL_LINK_RETRY_WAIT && link_state != SENTINEL_LINK_IDLE) {
        (void)transition(SENTINEL_LINK_EVT_DISCONNECTED);
    }
    if (conn == default_conn) {
        bt_conn_unref(default_conn);
        default_conn = NULL;
    }
    current_flow = FLOW_IDLE;
    (void)k_work_reschedule(&reconnect_work, K_SECONDS(2));
}

BT_CONN_CB_DEFINE(connection_callbacks) = {
    .connected = connected,
    .disconnected = disconnected
};

int main(void)
{
    int rc;

    k_work_init_delayable(&reconnect_work, reconnect_handler);
    k_work_init_delayable(&progress_work, progress_handler);
    rc = bt_enable(NULL);
    if (rc != 0) {
        LOG_ERR("Bluetooth initialization failed (%d)", rc);
        return 0;
    }
    printk("SENTINEL-BLE central fw=1.0.0 protocol=v%u\n", SENTINEL_PROTOCOL_VERSION);
    start_scan();
    for (;;) {
        k_sleep(K_FOREVER);
    }
    return 0;
}
