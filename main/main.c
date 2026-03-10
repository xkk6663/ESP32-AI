#include <stdio.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "led_ws2812.h"
#include "button_led.h"
#include "ws2812_app.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "driver/i2c_master.h"
#include "esp_lcd_panel_vendor.h"
#include "OLED.h"
#include "ui.h"
#include "callback.h"
#include "headfile.h"
#include "mic_app.h"

#define OLED_WIDTH 128
#define OLED_HEIGHT 64
#define OLED_I2C_ADDR 0x3C
#define OLED_I2C_PORT I2C_NUM_0
#define OLED_SDA_PIN 41
#define OLED_SCL_PIN 42

static const char *TAG = "hello_world";

// LED GPIO for WS2812
#define LED_GPIO_3 48

void app_main(void)
{
    // Initialize WS2812 on IO48 (LED_GPIO_3) for a single RGB LED
    ws2812_strip_handle_t strip = NULL;
    // gpio, number of LEDs, handle
    if (ws2812_init(LED_GPIO_3, 1, &strip) != ESP_OK) {
        ESP_LOGE(TAG, "ws2812_init failed");
    }

    ledc();
    init_buttons();

    // Initialize OLED panel
    oled_handles_t handles = oled_panel_init();

    // Initialize UI
    ui_init(handles.io_handle, handles.panel_handle);

    // Initialize microphone application
    if (mic_app_init() != ESP_OK) {
        ESP_LOGE(TAG, "mic_app_init failed");
    }

    while (1) {
        process_callbacks();
        ui_process();
        update_ws2812_color(strip);

        // Collect audio data for speech recognition
        // 关键修复点：严格验证MultiNet句柄和PSRAM内存指针
        mic_app_collect_data();

        // LVGL task handler
        lv_task_handler();

        vTaskDelay(10);
    }
}
