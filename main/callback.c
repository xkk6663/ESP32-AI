#include <stdio.h>
#include <stdbool.h>
#include "callback.h"
#include "button_led.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "headfile.h"

// LED GPIOs on the board
#define LED_GPIO_1 45
#define LED_GPIO_2 47

// Global variables for callbacks
volatile bool ui_button_released = false;

// Process button events and callbacks
void process_callbacks(void)
{
    static int click_count = 0;
    static uint32_t press_tick = 0;
    static uint32_t last_click_tick = 0;
    static const uint32_t DOUBLE_CLICK_INTERVAL = 300 / 10; // tick (10ms)
    static const uint32_t LONG_PRESS_TIME = 1200 / 10; // tick (10ms)
    static bool long_pressing = false;
    static bool waiting_release = false;
    static bool waiting_single = false;

    if (button_event == 1) {
        printf("Button pressed\n");
        button_event = 0;
        press_tick = xTaskGetTickCount();
        long_pressing = true;
        waiting_release = true;

        // 记录点击次数和时间
        if (press_tick - last_click_tick < DOUBLE_CLICK_INTERVAL) {
            click_count++;
        } else {
            click_count = 1;
        }
        last_click_tick = press_tick;
    } else if (button_event == 2) {
        printf("Button released\n");
        button_event = 0;
        ui_button_released = true; // Set flag for UI
        long_pressing = false;

        uint32_t release_tick = xTaskGetTickCount();
        if (waiting_release && (release_tick - press_tick < LONG_PRESS_TIME)) {
            if (click_count == 1) {
                // 第一次单击，延时判断是否为双击
                waiting_single = true;
            } else if (click_count == 2) {
                // 双击，切换LED2
                led2_state = !led2_state;
                gpio_set_level(LED_GPIO_2, led2_state);
                printf("Double click: LED2 toggled\n");
                click_count = 0;
                waiting_single = false;
            }
            waiting_release = false;
        }
    } else if (button2_event == 1) {
        printf("Button2 pressed\n");
        button2_event = 0;
        // 按下按键2，切换LED2
        led2_state = !led2_state;
        gpio_set_level(LED_GPIO_2, led2_state);
        printf("Button2: LED2 toggled\n");
    }

    // 长按检测（按下状态持续时间超过阈值）
    if (long_pressing) {
        uint32_t now = xTaskGetTickCount();
        if (now - press_tick > LONG_PRESS_TIME) {
            // 长按，关闭全部LED
            gpio_set_level(LED_GPIO_1, 0);
            gpio_set_level(LED_GPIO_2, 0);
            led1_state = 0;
            led2_state = 0;
            printf("Long press: All LEDs off\n");
            long_pressing = false; // 只触发一次
            click_count = 0;
            waiting_release = false;
            waiting_single = false;
        }
    }

    // 单击延时判断（如果延时内没有第二次按下则判定为单击）
    if (waiting_single && (xTaskGetTickCount() - last_click_tick > DOUBLE_CLICK_INTERVAL)) {
        // 单击，切换LED1
        led1_state = !led1_state;
        gpio_set_level(LED_GPIO_1, led1_state);
        printf("Single click: LED1 toggled\n");
        click_count = 0;
        waiting_single = false;
    }
}