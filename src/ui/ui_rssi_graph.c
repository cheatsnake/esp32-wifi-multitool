#include "ui_rssi_graph.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "display.h"
#include "esp_log.h"
#include "ui_detail.h"
#include "ui_widgets.h"
#include "wifi_scanner.h"

static const char *TAG = "ui_rssi_graph";

// 32 samples x 4 px horizontal spacing = 128 px wide trace, one sample per
// second -> ~32 s of history while walking around.
#define GRAPH_SAMPLES 32
#define GRAPH_COL_W 4
#define GRAPH_BAR_W 3
#define GRAPH_PLOT_X 2
#define GRAPH_PLOT_TOP 14
#define GRAPH_PLOT_BOTTOM 62
// Fixed vertical scale (dBm): stable while moving, no jumpy autoscaling.
#define GRAPH_RSSI_MIN (-90)
#define GRAPH_RSSI_MAX (-45)
// Header: SSID left, live reading right-aligned.
#define GRAPH_TITLE_X 2
#define GRAPH_TITLE_Y (DISPLAY_TOP_MARGIN + DISPLAY_TEXT_INSET_Y)
#define GRAPH_TITLE_MAX_CHARS 12

// Ring buffer of monitor samples, written by the event path.
static int8_t sample_rssi[GRAPH_SAMPLES];
static bool sample_found[GRAPH_SAMPLES];
static int sample_head;   // next write position
static int sample_count;  // samples stored (<= GRAPH_SAMPLES)

// AP being monitored (index into the last scan results), -1 = none.
static int graph_ap_index;

static void samples_clear(void) {
    sample_head = 0;
    sample_count = 0;
}

static int plot_height(int rssi) {
    if (rssi < GRAPH_RSSI_MIN) {
        rssi = GRAPH_RSSI_MIN;
    }
    if (rssi > GRAPH_RSSI_MAX) {
        rssi = GRAPH_RSSI_MAX;
    }
    int span = GRAPH_RSSI_MAX - GRAPH_RSSI_MIN;
    int h = ((rssi - GRAPH_RSSI_MIN) * (GRAPH_PLOT_BOTTOM - GRAPH_PLOT_TOP + 1)) / span;
    return h < 1 ? 1 : h;
}

static void draw_graph(void) {
    display_clear();

    // Header: truncated SSID and the most recent reading.
    const wifi_ap_record_t *r = wifi_scanner_record(graph_ap_index);
    if (r != NULL) {
        char title[GRAPH_TITLE_MAX_CHARS + 1];
        snprintf(title, sizeof(title), "%.12s",
                 r->ssid[0] != '\0' ? (const char *)r->ssid : "<hidden>");
        display_draw_string(GRAPH_TITLE_X, GRAPH_TITLE_Y, title);

        char now[12];
        int last = (sample_head + GRAPH_SAMPLES - 1) % GRAPH_SAMPLES;
        if (sample_count > 0 && sample_found[last]) {
            snprintf(now, sizeof(now), "%d dBm", (int)sample_rssi[last]);
        } else {
            snprintf(now, sizeof(now), "no sig");
        }
        // Right-aligned against the display edge.
        int now_x = DISPLAY_WIDTH - (int)strlen(now) * 6 - 2;
        display_draw_string(now_x, GRAPH_TITLE_Y, now);
    }

    // Dashed gridline at -70 dBm ("weak" threshold of the signal icon).
    int grid_y = GRAPH_PLOT_BOTTOM + 1 - plot_height(-70);
    for (int x = GRAPH_PLOT_X; x < DISPLAY_WIDTH - 2; x += GRAPH_COL_W) {
        display_fill_rect(x, grid_y, 2, 1);
    }

    // Signal trace, oldest first: the newest sample always ends at the right
    // edge. Consecutive valid samples are connected by a 1 px line; a lost
    // sample breaks the trace (tick at the bottom) and the next valid sample
    // starts a fresh segment with a dot so it stays visible on its own.
    bool have_prev = false;
    int prev_x = 0;
    int prev_y = 0;
    for (int i = 0; i < sample_count; i++) {
        int index = (sample_head - sample_count + i + GRAPH_SAMPLES * 2) % GRAPH_SAMPLES;
        int x = GRAPH_PLOT_X + i * GRAPH_COL_W + GRAPH_BAR_W / 2;
        if (!sample_found[index]) {
            display_fill_rect(x - 1, GRAPH_PLOT_BOTTOM, GRAPH_BAR_W, 1);
            have_prev = false;
            continue;
        }
        int y = GRAPH_PLOT_BOTTOM + 1 - plot_height(sample_rssi[index]);
        if (have_prev) {
            ui_draw_line(prev_x, prev_y, x, y);
        } else {
            display_fill_rect(x - 1, y - 1, 2, 2);
        }
        prev_x = x;
        prev_y = y;
        have_prev = true;
    }

    if (sample_count == 0) {
        display_draw_string(GRAPH_PLOT_X, 30, "Sampling...");
    }

    display_present();
}

bool ui_rssi_graph_show(int ap_index) {
    const wifi_ap_record_t *r = wifi_scanner_record(ap_index);
    if (r == NULL) {
        return false;
    }
    if (!wifi_scanner_start_monitor(r)) {
        ESP_LOGW(TAG, "monitor busy, AP %d", ap_index);
        return false;
    }
    graph_ap_index = ap_index;
    samples_clear();
    draw_graph();
    return true;
}

void ui_rssi_graph_redraw(void) {
    draw_graph();
}

void ui_rssi_graph_add_sample(int rssi, bool found) {
    if (graph_ap_index < 0) {
        return;
    }
    sample_rssi[sample_head] = (int8_t)(found ? rssi : 0);
    sample_found[sample_head] = found;
    sample_head = (sample_head + 1) % GRAPH_SAMPLES;
    if (sample_count < GRAPH_SAMPLES) {
        sample_count++;
    }
}

app_state_t ui_rssi_graph_handle_button(int button_id) {
    switch (button_id) {
    case BUTTON_ID_3: {
        // Spin to the AP detail page; the monitor keeps running in the
        // background so the graph fills while the info is shown.
        char lines[WIFI_SCANNER_MAX_LINES][WIFI_SCANNER_LINE_LEN];
        int count = wifi_scanner_format_details(graph_ap_index, lines,
                                                WIFI_SCANNER_MAX_LINES);
        if (count > 0) {
            ui_detail_show(lines, NULL, count, APP_STATE_RSSI_GRAPH);
            return APP_STATE_DETAIL;
        }
        break;
    }
    case BUTTON_ID_4:
        wifi_scanner_stop_monitor();
        graph_ap_index = -1;
        samples_clear();
        return APP_STATE_RESULTS;
    default:
        break;
    }
    return APP_STATE_RSSI_GRAPH;
}
