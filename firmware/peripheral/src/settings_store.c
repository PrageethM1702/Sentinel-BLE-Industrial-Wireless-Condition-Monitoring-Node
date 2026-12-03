#include "settings_store.h"

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#if defined(CONFIG_SENTINEL_PERSISTENCE) && CONFIG_SENTINEL_PERSISTENCE
#include <zephyr/settings/settings.h>
#endif

#include "sentinel/config.h"
#include "sentinel/protocol.h"

LOG_MODULE_REGISTER(sentinel_settings, LOG_LEVEL_INF);

#if defined(CONFIG_SENTINEL_PERSISTENCE) && CONFIG_SENTINEL_PERSISTENCE

static sentinel_config_t *load_target;
static sentinel_config_t pending_config;
static struct k_mutex pending_mutex;
static struct k_work_delayable save_work;

static int sentinel_settings_set(const char *name, size_t len,
                                settings_read_cb read_cb, void *cb_arg)
{
    uint8_t encoded[2];
    uint16_t value;
    ssize_t read_len;

    if (load_target == NULL || name == NULL || read_cb == NULL || len != sizeof(encoded)) {
        return -EINVAL;
    }
    read_len = read_cb(cb_arg, encoded, sizeof(encoded));
    if (read_len != sizeof(encoded)) {
        return read_len < 0 ? (int)read_len : -EINVAL;
    }
    value = sentinel_decode_u16_le(encoded);

    if (strcmp(name, "interval") == 0) {
        load_target->interval_ms = value;
    } else if (strcmp(name, "warning") == 0) {
        load_target->warning_threshold_mg = value;
    } else if (strcmp(name, "critical") == 0) {
        load_target->critical_threshold_mg = value;
    } else {
        return -ENOENT;
    }
    return 0;
}

SETTINGS_STATIC_HANDLER_DEFINE(sentinel_settings, "sentinel", NULL,
                               sentinel_settings_set, NULL, NULL);

static void save_work_handler(struct k_work *work)
{
    sentinel_config_t snapshot;
    uint8_t encoded[2];
    int rc;

    ARG_UNUSED(work);
    k_mutex_lock(&pending_mutex, K_FOREVER);
    snapshot = pending_config;
    k_mutex_unlock(&pending_mutex);

    sentinel_encode_u16_le(snapshot.interval_ms, encoded);
    rc = settings_save_one("sentinel/interval", encoded, sizeof(encoded));
    if (rc == 0) {
        sentinel_encode_u16_le(snapshot.warning_threshold_mg, encoded);
        rc = settings_save_one("sentinel/warning", encoded, sizeof(encoded));
    }
    if (rc == 0) {
        sentinel_encode_u16_le(snapshot.critical_threshold_mg, encoded);
        rc = settings_save_one("sentinel/critical", encoded, sizeof(encoded));
    }
    if (rc != 0) {
        LOG_ERR("configuration persistence failed (%d)", rc);
    } else {
        LOG_INF("configuration persisted to NVS settings");
    }
}

int sentinel_settings_load(sentinel_config_t *config)
{
    int rc;

    if (config == NULL) {
        return -EINVAL;
    }
    sentinel_config_defaults(config);
    load_target = config;

    rc = settings_subsys_init();
    if (rc != 0) {
        LOG_ERR("settings backend initialization failed (%d)", rc);
        load_target = NULL;
        return rc;
    }
    rc = settings_load_subtree("sentinel");
    load_target = NULL;
    if (rc != 0) {
        LOG_WRN("settings load failed (%d); defaults will be used", rc);
        sentinel_config_defaults(config);
        return rc;
    }
    if (sentinel_config_validate(config) != 0) {
        LOG_WRN("stored configuration is invalid; defaults will be used");
        sentinel_config_defaults(config);
        return -EINVAL;
    }
    LOG_INF("configuration loaded: interval=%u ms warning=%u mg critical=%u mg",
            config->interval_ms, config->warning_threshold_mg,
            config->critical_threshold_mg);
    return 0;
}

void sentinel_settings_schedule_save(const sentinel_config_t *config)
{
    if (config == NULL || sentinel_config_validate(config) != 0) {
        return;
    }
    k_mutex_lock(&pending_mutex, K_FOREVER);
    pending_config = *config;
    k_mutex_unlock(&pending_mutex);
    k_work_reschedule(&save_work, K_MSEC(100));
}

static int settings_store_init(void)
{
    k_mutex_init(&pending_mutex);
    k_work_init_delayable(&save_work, save_work_handler);
    return 0;
}

SYS_INIT(settings_store_init, APPLICATION, 80);

#else

int sentinel_settings_load(sentinel_config_t *config)
{
    if (config == NULL) {
        return -EINVAL;
    }
    sentinel_config_defaults(config);
    LOG_INF("persistence disabled in this build; using default configuration");
    return 0;
}

void sentinel_settings_schedule_save(const sentinel_config_t *config)
{
    ARG_UNUSED(config);
}

#endif
