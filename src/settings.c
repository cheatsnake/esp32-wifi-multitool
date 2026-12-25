#include "settings.h"

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

// Settings live in NVS namespace "settings", one u8 key per item so a single
// change rewrites only that entry. The NVS flash partition is initialized
// here (it used to be initialized in wifi_scanner_init).
static const char *TAG = "settings";

#define SETTINGS_NAMESPACE "settings"
#define KEY_SHOW_HIDDEN    "show_hidden"
#define KEY_SCAN_MODE      "scan_mode"
#define KEY_REGION         "region"
#define KEY_SORT           "sort"
#define KEY_TIMEOUT        "timeout"

static const settings_t defaults = {
    .show_hidden = true,
    .scan_mode = SETTINGS_SCAN_FAST,
    .region = SETTINGS_REGION_AUTO,
    .sort = SETTINGS_SORT_RSSI,
    .timeout = SETTINGS_TIMEOUT_30S,
};

static settings_t current;
static nvs_handle_t nvs_store;
static bool nvs_ready;

// Read a u8 key; return `fallback` if missing or >= max_exclusive.
static uint8_t load_u8(const char *key, uint8_t fallback, uint8_t max_exclusive) {
    uint8_t value = 0;
    if (nvs_get_u8(nvs_store, key, &value) == ESP_OK && value < max_exclusive) {
        return value;
    }
    return fallback;
}

static void store_u8(const char *key, uint8_t value) {
    if (!nvs_ready) {
        return;
    }
    esp_err_t err = nvs_set_u8(nvs_store, key, value);
    if (err == ESP_OK) {
        err = nvs_commit(nvs_store);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save %s failed: %s", key, esp_err_to_name(err));
    }
}

void settings_init(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    current = defaults;

    err = nvs_open(SETTINGS_NAMESPACE, NVS_READWRITE, &nvs_store);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open failed: %s", esp_err_to_name(err));
        return;
    }
    nvs_ready = true;

    current.show_hidden = load_u8(KEY_SHOW_HIDDEN, defaults.show_hidden ? 1 : 0, 2) != 0;
    current.scan_mode = (settings_scan_mode_t)load_u8(
        KEY_SCAN_MODE, (uint8_t)defaults.scan_mode, (uint8_t)SETTINGS_SCAN_MODE_COUNT);
    current.region = (settings_region_t)load_u8(
        KEY_REGION, (uint8_t)defaults.region, (uint8_t)SETTINGS_REGION_COUNT);
    current.sort = (settings_sort_t)load_u8(
        KEY_SORT, (uint8_t)defaults.sort, (uint8_t)SETTINGS_SORT_COUNT);
    current.timeout = (settings_timeout_t)load_u8(
        KEY_TIMEOUT, (uint8_t)defaults.timeout, (uint8_t)SETTINGS_TIMEOUT_COUNT);

    ESP_LOGI(TAG, "loaded: hidden=%d scan=%d region=%d sort=%d timeout=%d",
             current.show_hidden ? 1 : 0, (int)current.scan_mode,
             (int)current.region, (int)current.sort, (int)current.timeout);
}

const settings_t *settings_get(void) {
    return &current;
}

void settings_set_show_hidden(bool on) {
    current.show_hidden = on;
    store_u8(KEY_SHOW_HIDDEN, on ? 1 : 0);
}

void settings_set_scan_mode(settings_scan_mode_t mode) {
    current.scan_mode = mode;
    store_u8(KEY_SCAN_MODE, (uint8_t)mode);
}

void settings_set_region(settings_region_t region) {
    current.region = region;
    store_u8(KEY_REGION, (uint8_t)region);
}

void settings_set_sort(settings_sort_t sort) {
    current.sort = sort;
    store_u8(KEY_SORT, (uint8_t)sort);
}

void settings_set_timeout(settings_timeout_t timeout) {
    current.timeout = timeout;
    store_u8(KEY_TIMEOUT, (uint8_t)timeout);
}

void settings_reset_defaults(void) {
    current = defaults;
    store_u8(KEY_SHOW_HIDDEN, current.show_hidden ? 1 : 0);
    store_u8(KEY_SCAN_MODE, (uint8_t)current.scan_mode);
    store_u8(KEY_REGION, (uint8_t)current.region);
    store_u8(KEY_SORT, (uint8_t)current.sort);
    store_u8(KEY_TIMEOUT, (uint8_t)current.timeout);
}

const char *settings_region_code(settings_region_t region) {
    switch (region) {
    case SETTINGS_REGION_US:
        return "US";
    case SETTINGS_REGION_EU:
        return "EU";
    case SETTINGS_REGION_JP:
        return "JP";
    case SETTINGS_REGION_AUTO:
    default:
        return "01"; // world-safe regulatory domain
    }
}

uint32_t settings_timeout_ms(settings_timeout_t timeout) {
    switch (timeout) {
    case SETTINGS_TIMEOUT_15S:
        return 15000;
    case SETTINGS_TIMEOUT_30S:
        return 30000;
    case SETTINGS_TIMEOUT_1M:
        return 60000;
    case SETTINGS_TIMEOUT_2M:
        return 120000;
    case SETTINGS_TIMEOUT_5M:
        return 300000;
    default:
        return 30000;
    }
}
