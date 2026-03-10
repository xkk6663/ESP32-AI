#ifndef INMP441_H
#define INMP441_H

#include "esp_err.h"

#define INMP441_I2S_NUM I2S_NUM_0
#define INMP441_SAMPLE_RATE 44100
#define INMP441_BITS_PER_SAMPLE I2S_BITS_PER_SAMPLE_16BIT
#define INMP441_CHANNEL_FORMAT I2S_CHANNEL_FMT_ONLY_LEFT
#define INMP441_COMM_FORMAT I2S_COMM_FORMAT_I2S

// I2S pins
#define INMP441_BCK_IO 5
#define INMP441_WS_IO 4
#define INMP441_DATA_IN_IO 6

/**
 * @brief Initialize the INMP441 microphone
 * @return ESP_OK on success, ESP_FAIL on failure
 */
esp_err_t inmp441_init(void);

/**
 * @brief Read audio data from the INMP441 microphone
 * @param buffer Buffer to store the audio data (16-bit PCM)
 * @param len Number of samples to read
 * @return ESP_OK on success, ESP_FAIL on failure
 */
esp_err_t inmp441_read(int16_t *buffer, size_t len);

#endif // INMP441_H