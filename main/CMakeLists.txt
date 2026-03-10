idf_component_register(SRCS "mic_app.c" "ui.c" "OLED.c" "main.c" "button_led.c" "ws2812_app.c" "callback.c"
                       PRIV_REQUIRES spi_flash
                       INCLUDE_DIRS ""
                       REQUIRES "driver" "nvs_flash" "bsp" "esp_lvgl_port" "esp_lcd" "esp-sr" "esp_psram" )
