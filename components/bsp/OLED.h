#ifndef OLED_H
#define OLED_H

#include "esp_err.h"

// OLED I2C configuration
#define OLED_I2C_PORT I2C_NUM_0
#define OLED_SDA_PIN 41
#define OLED_SCL_PIN 42
#define OLED_I2C_FREQ 400000
#define OLED_ADDR 0x3C

// OLED dimensions
#define OLED_WIDTH 128
#define OLED_HEIGHT 64

// Function prototypes
esp_err_t oled_init(void);
esp_err_t oled_clear(void);
esp_err_t oled_fill(uint8_t data);
esp_err_t oled_display_on(void);
esp_err_t oled_display_off(void);

#endif // OLED_H