#ifndef SENTINEL_GATT_SERVICE_H
#define SENTINEL_GATT_SERVICE_H

#include <zephyr/bluetooth/conn.h>

#include "sentinel/types.h"

int sentinel_gatt_notify_sample(const sentinel_sample_t *sample);
int sentinel_gatt_notify_alarm_state(sentinel_alarm_state_t alarm);
void sentinel_gatt_service_connected(struct bt_conn *conn);
void sentinel_gatt_service_disconnected(struct bt_conn *conn);

#endif
