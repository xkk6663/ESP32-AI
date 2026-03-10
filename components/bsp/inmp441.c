#include "inmp441.h"
#include "driver/i2s.h"
#include "esp_log.h"
#include "sdkconfig.h"

static const char *TAG = "INMP441";

esp_err_t inmp441_init(void) {
    i2s_config_t i2s_config = {
        .mode = I2S_MODE_MASTER | I2S_MODE_RX,
        .sample_rate = INMP441_SAMPLE_RATE,
        .bits_per_sample = INMP441_BITS_PER_SAMPLE,
        .channel_format = INMP441_CHANNEL_FORMAT,
        .communication_format = INMP441_COMM_FORMAT,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = 64,
        .use_apll = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0
    };

    i2s_pin_config_t pin_config = {
        .bck_io_num = INMP441_BCK_IO,
        .ws_io_num = INMP441_WS_IO,
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num = INMP441_DATA_IN_IO
    };

    esp_err_t ret = i2s_driver_install(INMP441_I2S_NUM, &i2s_config, 0, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to install I2S driver: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = i2s_set_pin(INMP441_I2S_NUM, &pin_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set I2S pins: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "INMP441 initialized successfully");
    return ESP_OK;
}

esp_err_t inmp441_read(int16_t *buffer, size_t len) {
    size_t bytes_read = 0;
    esp_err_t ret = i2s_read(INMP441_I2S_NUM, buffer, len * sizeof(int16_t), &bytes_read, portMAX_DELAY);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read from I2S: %s", esp_err_to_name(ret));
        return ret;
    }
    if (bytes_read != len * sizeof(int16_t)) {
        ESP_LOGW(TAG, "Read %d bytes, expected %d", bytes_read, len * sizeof(int16_t));
    }
    return ESP_OK;
}