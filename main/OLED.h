#ifndef OLED_H
#define OLED_H

#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"

// Structure returned by oled_panel_init containing
// both IO and panel handles so callers can pass them
// around without relying on globals.
typedef struct {
    esp_lcd_panel_io_handle_t io_handle;
    esp_lcd_panel_handle_t panel_handle;
} oled_handles_t;

// Helper that creates and returns both IO and panel handles for LVGL.
oled_handles_t oled_panel_init(void);

#endif // OLED_H
