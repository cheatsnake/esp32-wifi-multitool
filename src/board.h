#pragma once

#include "driver/gpio.h"
#include "driver/i2c_master.h"

// Single source of truth for this board's wiring (ESP32-C3 SuperMini).
// Peripheral modules reference these names instead of hard-coding pins.

// Buttons: wired to GND, internal pull-ups, active-low.
#define BOARD_BTN1_GPIO GPIO_NUM_6
#define BOARD_BTN2_GPIO GPIO_NUM_7
#define BOARD_BTN3_GPIO GPIO_NUM_10
#define BOARD_BTN4_GPIO GPIO_NUM_20
#define BOARD_BTN_COUNT 4

// OLED: SSD1306 128x64 on I2C, no reset pin wired.
#define BOARD_I2C_NUM   I2C_NUM_0
#define BOARD_I2C_SDA   GPIO_NUM_3
#define BOARD_I2C_SCL   GPIO_NUM_4
#define BOARD_OLED_ADDR 0x3C

// Board-level init: installs the global GPIO ISR service. Call once early,
// before any peripheral that registers GPIO ISR handlers.
void board_init(void);
