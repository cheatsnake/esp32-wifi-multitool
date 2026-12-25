#include "board.h"

#include "driver/gpio.h"
#include "esp_log.h"

// Board-level GPIO plumbing shared by peripheral modules. Per-pin config
// (button input/pull-ups, I2C bus pins) stays in each peripheral's init.
static const char *TAG = "board";

void board_init(void) {
    // The GPIO ISR service is global; install it once here so peripheral
    // modules can register handlers without owning this shared resource.
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(err);
    }
}
