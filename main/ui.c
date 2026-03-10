#include "ui.h"
#include "esp_lvgl_port.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "lvgl.h"
#include "callback.h"
#include "headfile.h"

#define OLED_WIDTH 128
#define OLED_HEIGHT 64

static lv_obj_t *labels[3];
static lv_obj_t *arrow_label;
static int current_selection = 0;

void update_cursor(void) {
    if (lvgl_port_lock(0)) {
        lv_obj_align(arrow_label, LV_ALIGN_TOP_LEFT, 0, current_selection * 20);
        lvgl_port_unlock();
    }
}

void device1_hook(void) {
    // Placeholder for device1 hook
}

void device2_hook(void) {
    // Placeholder for device2 hook
}

void device3_hook(void) {
    // Placeholder for device3 hook
}

static void event_handler(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_CLICKED) {
        int index = (int)lv_event_get_user_data(e);
        if(index == 0) device1_hook();
        else if(index == 1) device2_hook();
        else if(index == 2) device3_hook();
    }
}

void ui_process(void) {
    if (ui_button_released) {
        current_selection = (current_selection + 1) % 3;
        update_cursor();
        ui_button_released = false;
    }
}

void ui_init(esp_lcd_panel_io_handle_t io_handle, esp_lcd_panel_handle_t panel_handle) {
    // Initialize LVGL
    const lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    lvgl_port_init(&lvgl_cfg);

    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = io_handle,
        .panel_handle = panel_handle,
        .buffer_size = OLED_WIDTH * OLED_HEIGHT,
        .double_buffer = true,
        .hres = OLED_WIDTH,
        .vres = OLED_HEIGHT,
        .monochrome = true,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .rotation = {
            .swap_xy = false,
            .mirror_x = true,
            .mirror_y = true,
        },
        .flags = {
            .swap_bytes = false,
            .sw_rotate = false,
        }
    };
    lv_disp_t *disp = lvgl_port_add_disp(&disp_cfg);
    (void)disp; // Suppress unused variable warning

    // Lock the mutex due to the LVGL APIs are not thread-safe
    if (lvgl_port_lock(0)) {
        // Create three labels for device1, device2, device3
        labels[0] = lv_label_create(lv_scr_act());
        lv_label_set_text(labels[0], "device1");
        lv_obj_align(labels[0], LV_ALIGN_TOP_LEFT, 10, 0);
        lv_obj_add_event_cb(labels[0], event_handler, LV_EVENT_CLICKED, (void*)0);

        labels[1] = lv_label_create(lv_scr_act());
        lv_label_set_text(labels[1], "device2");
        lv_obj_align(labels[1], LV_ALIGN_TOP_LEFT, 10, 20);
        lv_obj_add_event_cb(labels[1], event_handler, LV_EVENT_CLICKED, (void*)1);

        labels[2] = lv_label_create(lv_scr_act());
        lv_label_set_text(labels[2], "device3");
        lv_obj_align(labels[2], LV_ALIGN_TOP_LEFT, 10, 40);
        lv_obj_add_event_cb(labels[2], event_handler, LV_EVENT_CLICKED, (void*)2);

        // Create arrow label
        arrow_label = lv_label_create(lv_scr_act());
        lv_label_set_text(arrow_label, ">");
        update_cursor();

        lvgl_port_unlock();
    }
}

    // Yes.

    // But since I already edited, let's do that.

    // First, update OLED.h

