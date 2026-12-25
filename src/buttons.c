#include "buttons.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "event_bus.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

// Each module gets its own log tag, so log lines are self-attributing.
static const char *TAG = "buttons";

static QueueHandle_t queue;

// Internal event: "some pin had an edge". Only used between the ISR and
// button_task; semantic (debounced) events go to the event bus.
typedef struct {
    int button_id;
} button_event_t;

// Hardware wiring: buttons to these GPIOs, wired to GND, internal pull-ups.
#define BTN1 GPIO_NUM_6
#define BTN2 GPIO_NUM_7
#define BTN3 GPIO_NUM_10
#define BTN4 GPIO_NUM_20

// Table-driven buttons: one entry per button, no copy-pasted code blocks.
typedef struct {
    gpio_num_t pin;
    const char *label;
    bool prev_pressed; // last stable state, for edge detection
} button_t;

static button_t buttons[] = {
    { BTN1, "BTN1", false },
    { BTN2, "BTN2", false },
    { BTN3, "BTN3", false },
    { BTN4, "BTN4", false },
};
_Static_assert(sizeof(buttons) / sizeof(buttons[0]) == BUTTON_ID_4 + 1,
               "buttons table must match button_id_t");
#define BTN_COUNT (sizeof(buttons) / sizeof(buttons[0]))

// ISR: the only job is to report "some button had an edge" into the queue.
// Kept tiny and in IRAM: no logging, no blocking, FromISR API only.
static void IRAM_ATTR button_isr_handler(void *arg) {
    button_t *b = (button_t *)arg;
    button_event_t ev = { .button_id = (int)(b - buttons) };
    BaseType_t woken = pdFALSE;
    xQueueSendFromISR(queue, &ev, &woken);
    portYIELD_FROM_ISR(woken);
}

#define BTN_DEBOUNCE_MS 10 // wait this long for contact bounce to settle

static void button_task(void *arg) {
    for (;;) {
        button_event_t ev;

        if (xQueueReceive(queue, &ev, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        // Let the contact bounce settle, then read the real pin level.
        vTaskDelay(pdMS_TO_TICKS(BTN_DEBOUNCE_MS));

        button_t *b = &buttons[ev.button_id];
        bool pressed = !gpio_get_level(b->pin);
        if (pressed != b->prev_pressed) { // edge detection on the stable state
            b->prev_pressed = pressed;

            event_t out = {
                .type = pressed ? EVENT_BUTTON_PRESSED : EVENT_BUTTON_RELEASED,
                .data.button = {
                    .button_id = ev.button_id,
                    .name = b->label,
                },
            };
            event_bus_post(&out);
        }
    }
}

void buttons_init(void) {
    // Inputs with internal pull-ups, interrupt on both edges (press and release).
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << BTN1) | (1ULL << BTN2) | (1ULL << BTN3) | (1ULL << BTN4),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));

    // Create the queue BEFORE enabling interrupts: the ISR sends into it,
    // so it must already exist by the time the first edge can arrive.
    queue = xQueueCreate(10, sizeof(button_event_t));
    if (queue == NULL) {
        ESP_LOGE(TAG, "queue create failed");
        return;
    }

    // The ISR service is global: ESP_ERR_INVALID_STATE means someone already
    // installed it, which is fine to ignore.
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(err);
    }

    for (size_t i = 0; i < BTN_COUNT; i++) {
        ESP_ERROR_CHECK(gpio_isr_handler_add(buttons[i].pin, button_isr_handler, &buttons[i]));
    }

    // (name, stack size in bytes on ESP-IDF!, param, priority, handle)
    xTaskCreate(button_task, "buttons", 2048, NULL, 5, NULL);
}
