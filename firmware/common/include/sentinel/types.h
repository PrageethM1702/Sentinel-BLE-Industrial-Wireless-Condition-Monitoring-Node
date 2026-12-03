#ifndef SENTINEL_TYPES_H
#define SENTINEL_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#define SENTINEL_PROTOCOL_VERSION 1U
#define SENTINEL_DEFAULT_INTERVAL_MS 1000U
#define SENTINEL_MIN_INTERVAL_MS 100U
#define SENTINEL_MAX_INTERVAL_MS 60000U
#define SENTINEL_DEFAULT_WARNING_MG 1500U
#define SENTINEL_DEFAULT_CRITICAL_MG 2500U
#define SENTINEL_MIN_WARNING_MG 100U
#define SENTINEL_MAX_CRITICAL_MG 20000U
#define SENTINEL_MIN_THRESHOLD_GAP_MG 100U

typedef enum {
    SENTINEL_ALARM_NORMAL = 0,
    SENTINEL_ALARM_WARNING = 1,
    SENTINEL_ALARM_CRITICAL = 2,
    SENTINEL_ALARM_SENSOR_FAULT = 3
} sentinel_alarm_state_t;

typedef enum {
    SENTINEL_PROFILE_NORMAL = 0,
    SENTINEL_PROFILE_WARNING,
    SENTINEL_PROFILE_CRITICAL,
    SENTINEL_PROFILE_SENSOR_FAULT,
    SENTINEL_PROFILE_SEQUENCE
} sentinel_sensor_profile_t;

typedef struct {
    uint16_t interval_ms;
    uint16_t warning_threshold_mg;
    uint16_t critical_threshold_mg;
} sentinel_config_t;

typedef struct {
    int16_t temperature_centi_c;
    uint16_t humidity_centi_pct;
    uint16_t vibration_rms_mg;
    uint8_t simulated_battery_pct;
    bool valid;
} sentinel_sample_t;

typedef enum {
    SENTINEL_LINK_IDLE = 0,
    SENTINEL_LINK_SCANNING,
    SENTINEL_LINK_CONNECTING,
    SENTINEL_LINK_CONNECTED,
    SENTINEL_LINK_DISCOVERING,
    SENTINEL_LINK_SUBSCRIBING,
    SENTINEL_LINK_MONITORING,
    SENTINEL_LINK_RETRY_WAIT
} sentinel_link_state_t;

typedef enum {
    SENTINEL_LINK_EVT_START_SCAN = 0,
    SENTINEL_LINK_EVT_CONNECT_REQUESTED,
    SENTINEL_LINK_EVT_CONNECTED,
    SENTINEL_LINK_EVT_DISCOVERY_STARTED,
    SENTINEL_LINK_EVT_DISCOVERY_COMPLETE,
    SENTINEL_LINK_EVT_SUBSCRIPTIONS_COMPLETE,
    SENTINEL_LINK_EVT_DISCONNECTED,
    SENTINEL_LINK_EVT_RETRY
} sentinel_link_event_t;

#endif
