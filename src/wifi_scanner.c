#include "wifi_scanner.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "event_bus.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "settings.h"

static const char *TAG = "wifi_scanner";

// Last completed scan. Written only by scan_task, read by the UI task after
// EVENT_WIFI_SCAN_DONE has been posted.
static wifi_ap_record_t records[WIFI_SCANNER_MAX_APS];
static char labels[WIFI_SCANNER_MAX_APS][WIFI_SCANNER_LINE_LEN];
static const char *label_ptrs[WIFI_SCANNER_MAX_APS];
static int record_count;

static SemaphoreHandle_t scan_request;
static TaskHandle_t scan_task_handle;
static volatile bool scan_busy;

// Single-AP monitor state, written before the semaphore is given.
static volatile bool monitor_pending; // semaphore carry: run the monitor loop
static volatile bool monitor_run;     // cleared by stop; loop exits between passes
static uint8_t monitor_bssid[6];
static uint8_t monitor_channel;

static const char *auth_mode_name(wifi_auth_mode_t mode) {
    switch (mode) {
    case WIFI_AUTH_OPEN: return "OPEN";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA-PSK";
    case WIFI_AUTH_WPA2_PSK: return "WPA2-PSK";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2-PSK";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-ENT";
    case WIFI_AUTH_WPA3_PSK: return "WPA3-SAE";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3-SAE";
    case WIFI_AUTH_WAPI_PSK: return "WAPI-PSK";
    case WIFI_AUTH_OWE: return "OWE";
    case WIFI_AUTH_WPA3_ENT_192: return "WPA3-ENT192";
    case WIFI_AUTH_DPP: return "DPP";
    case WIFI_AUTH_WPA3_ENTERPRISE: return "WPA3-ENT";
    case WIFI_AUTH_WPA2_WPA3_ENTERPRISE: return "WPA2/WPA3-ENT";
    case WIFI_AUTH_WPA_ENTERPRISE: return "WPA-ENT";
    default: return "UNKNOWN";
    }
}

static const char *cipher_name(wifi_cipher_type_t cipher) {
    switch (cipher) {
    case WIFI_CIPHER_TYPE_NONE: return "NONE";
    case WIFI_CIPHER_TYPE_WEP40: return "WEP40";
    case WIFI_CIPHER_TYPE_WEP104: return "WEP104";
    case WIFI_CIPHER_TYPE_TKIP: return "TKIP";
    case WIFI_CIPHER_TYPE_CCMP: return "CCMP";
    case WIFI_CIPHER_TYPE_TKIP_CCMP: return "TKIP+CCMP";
    case WIFI_CIPHER_TYPE_AES_CMAC128: return "AES-CMAC";
    case WIFI_CIPHER_TYPE_SMS4: return "SMS4";
    case WIFI_CIPHER_TYPE_GCMP: return "GCMP";
    case WIFI_CIPHER_TYPE_GCMP256: return "GCMP256";
    case WIFI_CIPHER_TYPE_AES_GMAC128: return "AES-GMAC";
    case WIFI_CIPHER_TYPE_AES_GMAC256: return "AES-GMAC256";
    default: return "UNKNOWN";
    }
}

static const char *second_chan_name(wifi_second_chan_t second) {
    switch (second) {
    case WIFI_SECOND_CHAN_NONE: return "none";
    case WIFI_SECOND_CHAN_ABOVE: return "above";
    case WIFI_SECOND_CHAN_BELOW: return "below";
    default: return "?";
    }
}

static const char *bandwidth_name(wifi_bandwidth_t bandwidth) {
    switch (bandwidth) {
    case WIFI_BW20: return "20 MHz";
    case WIFI_BW40: return "40 MHz";
    case WIFI_BW80: return "80 MHz";
    case WIFI_BW160: return "160 MHz";
    case WIFI_BW80_BW80: return "80+80 MHz";
    default: return "?";
    }
}

static void phy_append(char *buf, size_t len, const char *mode) {
    size_t used = strlen(buf);
    snprintf(buf + used, len - used, "%s%s", used > 0 ? "/" : "", mode);
}

static void format_phy(const wifi_ap_record_t *r, char *buf, size_t len) {
    buf[0] = '\0';
    if (r->phy_11b) phy_append(buf, len, "11b");
    if (r->phy_11g) phy_append(buf, len, "11g");
    if (r->phy_11n) phy_append(buf, len, "11n");
    if (r->phy_lr) phy_append(buf, len, "LR");
    if (r->phy_11ax) phy_append(buf, len, "11ax");
    if (buf[0] == '\0') snprintf(buf, len, "-");
}

static const char *ftm_name(const wifi_ap_record_t *r) {
    if (r->ftm_responder && r->ftm_initiator) return "resp+init";
    if (r->ftm_responder) return "responder";
    if (r->ftm_initiator) return "initiator";
    return "none";
}

static const char *ssid_or_hidden(const wifi_ap_record_t *r) {
    return r->ssid[0] != '\0' ? (const char *)r->ssid : "<hidden>";
}

static void add_line(char (*lines)[WIFI_SCANNER_LINE_LEN], int *count, int max_lines,
                     const char *fmt, ...) {
    if (*count >= max_lines) {
        return;
    }
    va_list args;
    va_start(args, fmt);
    vsnprintf(lines[*count], WIFI_SCANNER_LINE_LEN, fmt, args);
    va_end(args);
    (*count)++;
}

// Order for the stored records; only 20 entries, so an insertion sort is fine.
static int compare_records(const wifi_ap_record_t *a, const wifi_ap_record_t *b,
                           settings_sort_t sort) {
    switch (sort) {
    case SETTINGS_SORT_CHANNEL:
        return (int)a->primary - (int)b->primary;
    case SETTINGS_SORT_NAME:
        return strcmp(ssid_or_hidden(a), ssid_or_hidden(b));
    case SETTINGS_SORT_RSSI:
    default:
        // Strongest first: a weaker than b sorts after b.
        return (int)b->rssi - (int)a->rssi;
    }
}

static void sort_records(uint16_t count) {
    settings_sort_t sort = settings_get()->sort;
    for (uint16_t i = 1; i < count; i++) {
        wifi_ap_record_t key = records[i];
        int j = (int)i - 1;
        while (j >= 0 && compare_records(&records[j], &key, sort) > 0) {
            records[j + 1] = records[j];
            j--;
        }
        records[j + 1] = key;
    }
}

// Copy scan results into module storage and build the menu labels.
static void store_records(uint16_t count) {
    if (count > WIFI_SCANNER_MAX_APS) {
        count = WIFI_SCANNER_MAX_APS;
    }
    sort_records(count);
    record_count = count;
    for (int i = 0; i < count; i++) {
        // 18 chars keep the label clear of the signal-strength icon on the right.
        snprintf(labels[i], sizeof(labels[i]), "%.18s", ssid_or_hidden(&records[i]));
        label_ptrs[i] = labels[i];
    }
    for (int i = count; i < WIFI_SCANNER_MAX_APS; i++) {
        label_ptrs[i] = NULL;
    }
}

// One monitor pass: scan only the target channel filtered by BSSID, then
// post the target's RSSI (or a not-found marker).
#define MONITOR_PASS_MIN_MS 100
#define MONITOR_PASS_MAX_MS 120
#define MONITOR_PERIOD_MS   1000 // target period between posted samples

static void post_rssi_sample(int rssi, bool found) {
    event_t ev = {
        .type = EVENT_WIFI_RSSI_SAMPLE,
        .data.rssi_sample = { .rssi = rssi, .found = found },
    };
    event_bus_post(&ev);
}

static void monitor_pass(void) {
    // wifi_scan_config_t.bssid is a POINTER to a filter MAC (NULL = no
    // filter); it must point at valid memory for the whole scan.
    wifi_scan_config_t cfg = {
        .channel = monitor_channel,
        .bssid = monitor_bssid,
        .scan_time = { .active = { .min = MONITOR_PASS_MIN_MS,
                                   .max = MONITOR_PASS_MAX_MS } },
    };

    int rssi = 0;
    bool found = false;
    esp_err_t err = esp_wifi_scan_start(&cfg, true);
    if (err == ESP_OK) {
        // Small stack buffer: we only need the target's record. Fetching
        // fewer records than the driver found does NOT free its list, so
        // clear it explicitly below to avoid leaking on busy channels.
        wifi_ap_record_t recs[4];
        uint16_t n = sizeof(recs) / sizeof(recs[0]);
        err = esp_wifi_scan_get_ap_records(&n, recs);
        if (err == ESP_OK) {
            for (int i = 0; i < (int)n; i++) {
                if (memcmp(recs[i].bssid, monitor_bssid, sizeof(monitor_bssid)) == 0) {
                    rssi = recs[i].rssi;
                    found = true;
                    break;
                }
            }
            esp_wifi_clear_ap_list();
        }
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "monitor scan failed: %s", esp_err_to_name(err));
        esp_wifi_clear_ap_list();
    }
    post_rssi_sample(rssi, found);
}

// Repeated monitor passes until wifi_scanner_stop_monitor() clears
// monitor_run. The pass itself takes ~150 ms, so the delay is shortened to
// hit the target period. A stop issued before the first pass simply makes
// the loop fall straight through.
static void monitor_loop(void) {
    while (monitor_run) {
        int64_t start_us = esp_timer_get_time();
        monitor_pass();
        if (!monitor_run) {
            break;
        }
        int64_t elapsed_ms = (esp_timer_get_time() - start_us) / 1000;
        int32_t delay_ms = MONITOR_PERIOD_MS - (int32_t)elapsed_ms;
        if (delay_ms > 0) {
            vTaskDelay(pdMS_TO_TICKS(delay_ms));
        }
    }
    scan_busy = false;
}

// Runs the blocking scan off the UI loop so buttons stay responsive.
static void scan_task(void *arg) {
    (void)arg;
    for (;;) {
        if (xSemaphoreTake(scan_request, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        if (monitor_pending) {
            monitor_pending = false;
            monitor_loop();
            continue;
        }

        // Scan parameters come from the user settings at scan time.
        const settings_t *s = settings_get();
        wifi_scan_config_t cfg = {
            .show_hidden = s->show_hidden,
        };
        if (s->scan_mode == SETTINGS_SCAN_THOROUGH) {
            // Longer dwell per channel so weak APs are not missed.
            cfg.scan_time.active.min = 120;
            cfg.scan_time.active.max = 150;
        }
        esp_err_t err = esp_wifi_scan_start(&cfg, true);

        int found = -1;
        if (err == ESP_OK) {
            // fetch as many records as we can store; frees the driver list
            uint16_t n = WIFI_SCANNER_MAX_APS;
            err = esp_wifi_scan_get_ap_records(&n, records);
            if (err == ESP_OK) {
                found = (int)n;
            }
        }
        if (found < 0) {
            ESP_LOGE(TAG, "scan failed: %s", esp_err_to_name(err));
            esp_wifi_clear_ap_list();
            record_count = 0;
        } else {
            store_records((uint16_t)found);
            found = record_count;
            ESP_LOGI(TAG, "scan found %d APs", found);
        }

        scan_busy = false;
        event_t ev = {
            .type = EVENT_WIFI_SCAN_DONE,
            .data.scan = { .ap_count = found },
        };
        event_bus_post(&ev);
    }
}

void wifi_scanner_init(void) {
    // NVS is initialized by settings_init() earlier in the boot order.
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    wifi_init_config_t wifi_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&wifi_cfg));
    // No credentials are stored: keep everything in RAM.
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    wifi_scanner_apply_region();

    scan_request = xSemaphoreCreateBinary();
    if (scan_request == NULL) {
        ESP_LOGE(TAG, "semaphore create failed");
        return;
    }
    if (xTaskCreate(scan_task, "wifi_scan", 4096, NULL, 4, &scan_task_handle) != pdPASS) {
        ESP_LOGE(TAG, "scan task create failed");
        scan_task_handle = NULL;
    }
}

void wifi_scanner_apply_region(void) {
    // Callable any time after esp_wifi_start(); re-applied when the setting
    // changes. AUTO maps to "01" (world-safe channels 1-11).
    const char *code = settings_region_code(settings_get()->region);
    esp_err_t err = esp_wifi_set_country_code(code, false);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "set country %s failed: %s", code, esp_err_to_name(err));
    }
}

bool wifi_scanner_start_scan(void) {
    if (scan_request == NULL || scan_task_handle == NULL || scan_busy) {
        return false;
    }
    scan_busy = true;
    xSemaphoreGive(scan_request);
    return true;
}

bool wifi_scanner_start_monitor(const wifi_ap_record_t *ap) {
    if (ap == NULL || scan_request == NULL || scan_task_handle == NULL || scan_busy) {
        return false;
    }
    memcpy(monitor_bssid, ap->bssid, sizeof(monitor_bssid));
    monitor_channel = ap->primary;
    monitor_run = true;
    monitor_pending = true;
    scan_busy = true;
    xSemaphoreGive(scan_request);
    return true;
}

void wifi_scanner_stop_monitor(void) {
    monitor_run = false;
    // If the task has not picked up the start request yet, monitor_loop()
    // will see monitor_run == false and exit immediately.
}

int wifi_scanner_count(void) {
    return record_count;
}

const char *const *wifi_scanner_labels(void) {
    return label_ptrs;
}

const wifi_ap_record_t *wifi_scanner_record(int index) {
    if (index < 0 || index >= record_count) {
        return NULL;
    }
    return &records[index];
}

int wifi_scanner_format_details(int index,
                                char (*lines)[WIFI_SCANNER_LINE_LEN],
                                int max_lines) {
    if (lines == NULL || max_lines <= 0 || index < 0 || index >= record_count) {
        return 0;
    }
    const wifi_ap_record_t *r = &records[index];

    char phy[WIFI_SCANNER_LINE_LEN];
    format_phy(r, phy, sizeof(phy));

    int n = 0;
    add_line(lines, &n, max_lines, "SSID: %s", ssid_or_hidden(r));
    add_line(lines, &n, max_lines, "MAC %02X:%02X:%02X:%02X:%02X:%02X",
             r->bssid[0], r->bssid[1], r->bssid[2],
             r->bssid[3], r->bssid[4], r->bssid[5]);
    add_line(lines, &n, max_lines, "Signal: %d dBm", (int)r->rssi);
    add_line(lines, &n, max_lines, "Channel: %u", (unsigned)r->primary);
    add_line(lines, &n, max_lines, "Width: %s", bandwidth_name(r->bandwidth));
    add_line(lines, &n, max_lines, "2nd chan: %s", second_chan_name(r->second));
    add_line(lines, &n, max_lines, "Auth: %s", auth_mode_name(r->authmode));
    add_line(lines, &n, max_lines, "Pairwise: %s", cipher_name(r->pairwise_cipher));
    add_line(lines, &n, max_lines, "Group: %s", cipher_name(r->group_cipher));
    add_line(lines, &n, max_lines, "PHY: %s", phy);
    add_line(lines, &n, max_lines, "WPS: %s", r->wps ? "yes" : "no");
    add_line(lines, &n, max_lines, "FTM: %s", ftm_name(r));
    if (r->country.cc[0] != '\0') {
        if (r->country.nchan > 0) {
            add_line(lines, &n, max_lines, "Country: %.2s [%u-%u]", r->country.cc,
                     (unsigned)r->country.schan,
                     (unsigned)(r->country.schan + r->country.nchan - 1));
        } else {
            add_line(lines, &n, max_lines, "Country: %.2s", r->country.cc);
        }
    }
    add_line(lines, &n, max_lines, "Band: 2.4 GHz");
    add_line(lines, &n, max_lines, "Antenna: ANT%d", (int)r->ant);
    return n;
}
