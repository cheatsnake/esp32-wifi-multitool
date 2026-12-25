# ESP32 WiFi Multitool

Tiny ESP32 firmware for analyzing Wi-Fi access points.

<img src="docs/screens.png" alt="Screens example">

<img src="docs/breadboard.webp" alt="Breadboard setup example">

This project was built for fun, as an experiment in creating a menu-based UI controlled by 4 buttons and working with common Wi-Fi functions of ESP32 boards.

## Requirements

- ESP32-C3 SuperMini board
- SSD1306 128x64 OLED display (I2C, address 0x3C)
- 4 momentary push buttons (wired to GND, internal pull-ups are used)
- [PlatformIO](https://platformio.org/) with the ESP-IDF framework

Feel free to set up your wiring in `src/board.h`.

## Commands

```bash
# Build
pio run -e esp32c3supermini

# Flash
pio run -e esp32c3supermini -t upload

# Monitor (115200 baud)
pio run -e esp32c3supermini -t monitor
```

## Other boards

The firmware is written for the ESP32-C3 SuperMini, but should run on other ESP32 variants with minor changes:

- Add a new PlatformIO environment in `platformio.ini` (board type and matching build flags).
- Adjust the pin assignments in `src/board.h` (I2C pins for the display and GPIOs for the 4 buttons) — all wiring constants live there only.
- Regenerate or adapt the `sdkconfig` for the new target (put persistent changes in `sdkconfig.defaults`).

## License

Released under [MIT](LICENSE) license.
