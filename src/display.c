#include "display.h"

#include "driver/i2c_master.h"
#include "ssd1306.h"

#define I2C_MASTER_SDA_IO 3 // OLED SDA
#define I2C_MASTER_SCL_IO 4 // OLED SCL
#define OLED_I2C_ADDR     0x3C

static ssd1306_handle_t display_inst;

void display_init(void) {
    // I2C master bus on the OLED pins
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus_handle;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus_handle));

    // SSD1306 128x64 on I2C, no reset pin wired
    ssd1306_config_t cfg = {
        .bus = SSD1306_I2C,
        .width = 128,
        .height = 64,
        .iface.i2c = {
            .port = I2C_NUM_0,
            .addr = OLED_I2C_ADDR,
            .rst_gpio = GPIO_NUM_NC,
        },
    };

    ESP_ERROR_CHECK(ssd1306_new_i2c(&cfg, &display_inst));
    ESP_ERROR_CHECK(ssd1306_clear(display_inst));
}

void display_clear(void) {
    ESP_ERROR_CHECK(ssd1306_clear(display_inst));
}

void display_draw_string(int x, int y, const char *text) {
    ESP_ERROR_CHECK(ssd1306_draw_text(display_inst, x, y, text, true));
}

void display_draw_rect(int x, int y, int w, int h) {
    ESP_ERROR_CHECK(ssd1306_draw_rect(display_inst, x, y, w, h, false));
}

void display_fill_rect(int x, int y, int w, int h) {
    ESP_ERROR_CHECK(ssd1306_draw_rect(display_inst, x, y, w, h, true));
}

void display_present(void) {
    ESP_ERROR_CHECK(ssd1306_display(display_inst));
}
