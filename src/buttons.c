#include "buttons.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Each module gets its own log tag, so log lines are self-attributing.
static const char *TAG = "buttons";

// Hardware wiring: buttons to these GPIOs, wired to GND, internal pull-ups.
#define BTN1 GPIO_NUM_6
#define BTN2 GPIO_NUM_7
#define BTN3 GPIO_NUM_10
#define BTN4 GPIO_NUM_20

#define BTN_POLL_PERIOD_MS 10 // poll period doubles as a rough debounce filter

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
#define BTN_COUNT (sizeof(buttons) / sizeof(buttons[0]))

// FreeRTOS task: polls all buttons, logs only on state change.
static void button_task(void *arg) {
    for (;;) {
        for (size_t i = 0; i < BTN_COUNT; i++) {
            button_t *b = &buttons[i];
            // Pull-up wiring: pressed button pulls the pin low, so 0 = pressed.
            bool pressed = !gpio_get_level(b->pin);
            if (pressed != b->prev_pressed) { // edge detection
                b->prev_pressed = pressed;
                ESP_LOGI(TAG, "%s %s", b->label, pressed ? "pressed" : "released");
            }
        }
        // Blocked state for the rest of the period: consumes no CPU.
        vTaskDelay(pdMS_TO_TICKS(BTN_POLL_PERIOD_MS));
    }
}

void buttons_init(void) {
    // One config for all four pins: inputs with internal pull-ups, no interrupts yet.
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << BTN1) | (1ULL << BTN2) | (1ULL << BTN3) | (1ULL << BTN4),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));

    // (name, stack size in bytes on ESP-IDF!, param, priority, handle)
    xTaskCreate(button_task, "buttons", 2048, NULL, 5, NULL);
}
