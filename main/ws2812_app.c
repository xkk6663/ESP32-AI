#include "ws2812_app.h"
#include "led_ws2812.h"
#include "mic_app.h"

// Update WS2812 color based on light state
void update_ws2812_color(ws2812_strip_handle_t strip)
{
    if (strip) {
        bool light_on = mic_app_get_light_state();
        if (light_on) {
            // Turn on red light
            ws2812_write(strip, 0, 255, 0, 0); // Red
        } else {
            // Turn off light
            ws2812_write(strip, 0, 0, 0, 0); // Black
        }
    }
}