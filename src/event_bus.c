#include "event_bus.h"

#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

static const char *TAG = "event_bus";

#define EVENT_QUEUE_LEN 16

// The bus is a plain FreeRTOS queue. It is thread-safe, so any number of
// tasks can post into it concurrently; the consumer is the only reader.
static QueueHandle_t bus;

void event_bus_init(void) {
    bus = xQueueCreate(EVENT_QUEUE_LEN, sizeof(event_t));
    if (bus == NULL) {
        ESP_LOGE(TAG, "queue create failed");
    }
}

bool event_bus_post(const event_t *ev) {
    if (bus == NULL) {
        return false;
    }
    // Zero timeout: never block a module because the consumer is slow.
    if (xQueueSend(bus, ev, 0) != pdTRUE) {
        ESP_LOGW(TAG, "queue full, dropped event type=%d", (int)ev->type);
        return false;
    }
    return true;
}

bool IRAM_ATTR event_bus_post_from_isr(const event_t *ev) {
    if (bus == NULL) {
        return false;
    }
    BaseType_t woken = pdFALSE;
    bool ok = xQueueSendFromISR(bus, ev, &woken) == pdTRUE;
    // Let the scheduler switch to the consumer right after the ISR exits.
    portYIELD_FROM_ISR(woken);
    return ok;
}

bool event_bus_wait(event_t *ev, uint32_t timeout_ms) {
    if (bus == NULL) {
        return false;
    }
    TickType_t ticks = (timeout_ms == EVENT_WAIT_FOREVER)
                           ? portMAX_DELAY
                           : pdMS_TO_TICKS(timeout_ms);
    return xQueueReceive(bus, ev, ticks) == pdTRUE;
}
