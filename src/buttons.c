#include "buttons.h"

#include "board.h"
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

// Table-driven buttons: one entry per button, no copy-pasted code blocks.
typedef struct {
    gpio_num_t pin;
    const char *label;
    bool prev_pressed; // last stable state, for edge detection
} button_t;

static button_t buttons[] = {
    { BOARD_BTN1_GPIO, "BTN1", false },
    { BOARD_BTN2_GPIO, "BTN2", false },
    { BOARD_BTN3_GPIO, "BTN3", false },
    { BOARD_BTN4_GPIO, "BTN4", false },
};
_Static_assert(sizeof(buttons) / sizeof(buttons[0]) == BUTTON_ID_4 + 1,
               "buttons table must match button_id_t");
_Static_assert(sizeof(buttons) / sizeof(buttons[0]) == BOARD_BTN_COUNT,
               "buttons table must match board wiring");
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
    // Mask built from the table so pins are listed only once (in board.h).
    uint64_t pin_mask = 0;
    for (size_t i = 0; i < BTN_COUNT; i++) {
        pin_mask |= 1ULL << buttons[i].pin;
    }
    gpio_config_t cfg = {
        .pin_bit_mask = pin_mask,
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

    // board_init() installed the global GPIO ISR service before us.

    for (size_t i = 0; i < BTN_COUNT; i++) {
        ESP_ERROR_CHECK(gpio_isr_handler_add(buttons[i].pin, button_isr_handler, &buttons[i]));
    }

    // (name, stack size in bytes on ESP-IDF!, param, priority, handle)
    xTaskCreate(button_task, "buttons", 2048, NULL, 5, NULL);
}
