#include "ui_sysinfo.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_idf_version.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "ui_detail.h"

// System info page, rendered on the shared scrollable detail page so it can
// hold more than the five visible rows. BTN1/BTN2 scroll, BTN3 refreshes the
// live fields (uptime/heap), BTN4 returns to the main menu.

static const char *chip_model_name(esp_chip_model_t model) {
    switch (model) {
    case CHIP_ESP32:
        return "ESP32";
    case CHIP_ESP32S2:
        return "ESP32-S2";
    case CHIP_ESP32S3:
        return "ESP32-S3";
    case CHIP_ESP32C3:
        return "ESP32-C3";
    case CHIP_ESP32C2:
        return "ESP32-C2";
    case CHIP_ESP32C6:
        return "ESP32-C6";
    case CHIP_ESP32H2:
        return "ESP32-H2";
    case CHIP_ESP32P4:
        return "ESP32-P4";
    case CHIP_ESP32C61:
        return "ESP32-C61";
    case CHIP_ESP32C5:
        return "ESP32-C5";
    case CHIP_ESP32H21:
        return "ESP32-H21";
    case CHIP_ESP32H4:
        return "ESP32-H4";
    default:
        return "Unknown";
    }
}

static const char *reset_reason_name(esp_reset_reason_t reason) {
    switch (reason) {
    case ESP_RST_POWERON:
        return "Power-on";
    case ESP_RST_EXT:
        return "External pin";
    case ESP_RST_SW:
        return "Software";
    case ESP_RST_PANIC:
        return "Panic";
    case ESP_RST_INT_WDT:
        return "Int WDT";
    case ESP_RST_TASK_WDT:
        return "Task WDT";
    case ESP_RST_WDT:
        return "Other WDT";
    case ESP_RST_DEEPSLEEP:
        return "Deep sleep";
    case ESP_RST_BROWNOUT:
        return "Brownout";
    case ESP_RST_SDIO:
        return "SDIO";
    case ESP_RST_USB:
        return "USB";
    case ESP_RST_JTAG:
        return "JTAG";
    case ESP_RST_EFUSE:
        return "EFUSE";
    case ESP_RST_PWR_GLITCH:
        return "Pwr glitch";
    case ESP_RST_CPU_LOCKUP:
        return "CPU lockup";
    default:
        return "Unknown";
    }
}

// One info row, truncated to the detail page's line width. Formats through a
// varargs helper so -Wformat-truncation does not reject bounded numeric fields
// whose compiler-known worst case exceeds the 20 visible characters.
static void format_line(char *line, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, WIFI_SCANNER_LINE_LEN, fmt, args);
    va_end(args);
}

static void append_feature(char *buf, size_t size, const char *name) {
    size_t len = strlen(buf);
    snprintf(buf + len, size - len, "%s%s", len > 0 ? " " : "", name);
}

static int build_lines(char lines[][WIFI_SCANNER_LINE_LEN]) {
    int count = 0;

    esp_chip_info_t chip;
    esp_chip_info(&chip);
    format_line(lines[count++], "Device: %s", chip_model_name(chip.model));
    // Chip revision is encoded as MXX (major * 100 + minor).
    format_line(lines[count++], "Rev v%u.%u, %u core%s",
                (unsigned)(chip.revision / 100), (unsigned)(chip.revision % 100),
                (unsigned)chip.cores, chip.cores == 1 ? "" : "s");

    const esp_app_desc_t *app = esp_app_get_description();
    format_line(lines[count++], "FW: %.16s", app->version);
    format_line(lines[count++], "IDF: %.15s", esp_get_idf_version());

    int64_t uptime_s = esp_timer_get_time() / 1000000;
    unsigned days = (unsigned)(uptime_s / 86400);
    unsigned hours = (unsigned)((uptime_s % 86400) / 3600);
    unsigned minutes = (unsigned)((uptime_s % 3600) / 60);
    unsigned seconds = (unsigned)(uptime_s % 60);
    format_line(lines[count++], "Uptime %ud %02u:%02u:%02u", days, hours,
                minutes, seconds);

    format_line(lines[count++], "Heap free: %u KB",
                (unsigned)(esp_get_free_heap_size() / 1024));
    format_line(lines[count++], "Heap min: %u KB",
                (unsigned)(esp_get_minimum_free_heap_size() / 1024));

    char radio[14] = "";
    if (chip.features & CHIP_FEATURE_WIFI_BGN) {
        append_feature(radio, sizeof(radio), "WiFi");
    }
    if (chip.features & CHIP_FEATURE_BLE) {
        append_feature(radio, sizeof(radio), "BLE");
    }
    if (chip.features & CHIP_FEATURE_BT) {
        append_feature(radio, sizeof(radio), "BT");
    }
    format_line(lines[count++], "Radio: %s", radio[0] != '\0' ? radio : "none");

    uint8_t mac[6] = {0};
    if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK) {
        // Dotted Cisco-style notation keeps the label and all 6 bytes in 18 chars.
        format_line(lines[count++], "MAC %02X%02X.%02X%02X.%02X%02X", mac[0],
                    mac[1], mac[2], mac[3], mac[4], mac[5]);
    } else {
        format_line(lines[count++], "MAC unavailable");
    }

    format_line(lines[count++], "App: %.15s", app->project_name);
    format_line(lines[count++], "Built: %.13s", app->date);
    format_line(lines[count++], "Time: %.10s", app->time);
    format_line(lines[count++], "Reset: %s",
                reset_reason_name(esp_reset_reason()));

    return count;
}

void ui_sysinfo_show(void) {
    char lines[WIFI_SCANNER_MAX_LINES][WIFI_SCANNER_LINE_LEN];
    int count = build_lines(lines);
    ui_detail_show(lines, NULL, count, APP_STATE_MAIN_MENU);
}

void ui_sysinfo_redraw(void) {
    // The info lines live on the shared detail page; redraw it in place.
    ui_detail_redraw();
}

app_state_t ui_sysinfo_handle_button(int button_id) {
    if (button_id == BUTTON_ID_3) {
        ui_sysinfo_show();
        return APP_STATE_SYSINFO;
    }
    app_state_t next = ui_detail_handle_button(button_id);
    return next == APP_STATE_DETAIL ? APP_STATE_SYSINFO : next;
}
