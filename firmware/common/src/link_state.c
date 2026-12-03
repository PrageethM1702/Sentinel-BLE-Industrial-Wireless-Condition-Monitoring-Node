#include "sentinel/link_state.h"

#include <stddef.h>

int sentinel_link_apply(sentinel_link_state_t *state, sentinel_link_event_t event)
{
    if (state == NULL) {
        return -1;
    }

    switch (event) {
    case SENTINEL_LINK_EVT_START_SCAN:
        if (*state != SENTINEL_LINK_IDLE && *state != SENTINEL_LINK_RETRY_WAIT) return -1;
        *state = SENTINEL_LINK_SCANNING;
        break;
    case SENTINEL_LINK_EVT_CONNECT_REQUESTED:
        if (*state != SENTINEL_LINK_SCANNING) return -1;
        *state = SENTINEL_LINK_CONNECTING;
        break;
    case SENTINEL_LINK_EVT_CONNECTED:
        if (*state != SENTINEL_LINK_CONNECTING) return -1;
        *state = SENTINEL_LINK_CONNECTED;
        break;
    case SENTINEL_LINK_EVT_DISCOVERY_STARTED:
        if (*state != SENTINEL_LINK_CONNECTED) return -1;
        *state = SENTINEL_LINK_DISCOVERING;
        break;
    case SENTINEL_LINK_EVT_DISCOVERY_COMPLETE:
        if (*state != SENTINEL_LINK_DISCOVERING) return -1;
        *state = SENTINEL_LINK_SUBSCRIBING;
        break;
    case SENTINEL_LINK_EVT_SUBSCRIPTIONS_COMPLETE:
        if (*state != SENTINEL_LINK_SUBSCRIBING) return -1;
        *state = SENTINEL_LINK_MONITORING;
        break;
    case SENTINEL_LINK_EVT_DISCONNECTED:
        if (*state == SENTINEL_LINK_IDLE || *state == SENTINEL_LINK_RETRY_WAIT) return -1;
        *state = SENTINEL_LINK_RETRY_WAIT;
        break;
    case SENTINEL_LINK_EVT_RETRY:
        if (*state != SENTINEL_LINK_RETRY_WAIT) return -1;
        *state = SENTINEL_LINK_SCANNING;
        break;
    default:
        return -1;
    }
    return 0;
}
