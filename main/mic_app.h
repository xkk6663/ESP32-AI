#ifndef MIC_APP_H
#define MIC_APP_H

#include "esp_err.h"
#include <stdbool.h>

/**
 * @brief Initialize the microphone application with PSRAM optimization
 * @return ESP_OK on success, ESP_FAIL on failure
 */
esp_err_t mic_app_init(void);

/**
 * @brief Collect audio data from the microphone
 * This function reads a buffer of audio samples and processes them using PSRAM
 */
void mic_app_collect_data(void);

/**
 * @brief Get the current light state
 * @return true if light is on, false otherwise
 */
bool mic_app_get_light_state(void);

/**
 * @brief Cleanup microphone application resources and free PSRAM
 * This function properly releases all allocated memory including PSRAM
 */
void mic_app_cleanup(void);

#endif // MIC_APP_H
