#include <stdio.h>
#include <stdbool.h>
#include "button_led.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "headfile.h"

// LED GPIOs on the board
#define LED_GPIO_1 45
#define LED_GPIO_2 47

// Button GPIO
#define BUTTON_GPIO 40
#define BUTTON2_GPIO 39

// Global variables for LED and button states
volatile int led1_state = 1; // 1:亮, 0:灭
volatile int led2_state = 1; // 1:亮, 0:灭
volatile int button_event = 0; // 1:按下, 2:松开
volatile int button2_event = 0; // 1:按下, 2:松开

// Initialize LEDs: config GPIOs as outputs and set default state (on)
void ledc(void)
{
    gpio_reset_pin(LED_GPIO_1);
    gpio_reset_pin(LED_GPIO_2);

    gpio_set_direction(LED_GPIO_1, GPIO_MODE_OUTPUT);
    gpio_set_direction(LED_GPIO_2, GPIO_MODE_OUTPUT);

    // 默认点亮所有LED（高电平）。如为低电平有效请改为0。
    gpio_set_level(LED_GPIO_1, 1);
    gpio_set_level(LED_GPIO_2, 1);
}

// 按键中断回调
static void IRAM_ATTR button_isr_handler(void* arg)
{
    int level = gpio_get_level(BUTTON_GPIO);
    if (level == 0) {
        // 按下
        button_event = 1;
    } else {
        // 松开
        button_event = 2;
    }
}

static void IRAM_ATTR button2_isr_handler(void* arg)
{
    int level = gpio_get_level(BUTTON2_GPIO);
    if (level == 0) {
        // 按下
        button2_event = 1;
    } else {
        // 松开
        button2_event = 2;
    }
}

// Initialize buttons and interrupts
void init_buttons(void)
{
    // 配置按键为输入，上拉
    gpio_reset_pin(BUTTON_GPIO);
    gpio_set_direction(BUTTON_GPIO, GPIO_MODE_INPUT);
    gpio_pullup_en(BUTTON_GPIO);

    // 配置中断为任意边沿（按下/松开均触发）
    gpio_set_intr_type(BUTTON_GPIO, GPIO_INTR_ANYEDGE);

    // 安装ISR服务
    gpio_install_isr_service(0);
    gpio_isr_handler_add(BUTTON_GPIO, button_isr_handler, NULL);
    
    // 配置按键2为输入，上拉
    gpio_reset_pin(BUTTON2_GPIO);
    gpio_set_direction(BUTTON2_GPIO, GPIO_MODE_INPUT);
    gpio_pullup_en(BUTTON2_GPIO);

    // 配置中断为任意边沿（按下/松开均触发）
    gpio_set_intr_type(BUTTON2_GPIO, GPIO_INTR_ANYEDGE);

    // 安装ISR服务
    gpio_isr_handler_add(BUTTON2_GPIO, button2_isr_handler, NULL);
}