#ifndef UI_H
#define UI_H

#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"

void ui_init(esp_lcd_panel_io_handle_t io_handle, esp_lcd_panel_handle_t panel_handle);
void ui_process(void);
void device1_hook(void);
void device2_hook(void);
void device3_hook(void);

#endif
