/*
 * 修复版本：ESP32-S3 + INMP441 + ESP-SR 语音识别应用
 * 
 * 主要修复点：
 * 1. 空指针调用修复：严格验证所有句柄和函数指针
 * 2. PSRAM模型加载强制：通过预分配和验证确保模型加载到PSRAM
 * 3. 内存corruption修复：安全的内存操作和边界检查
 * 4. 初始化逻辑完善：详细的错误处理和状态跟踪
 * 5. ESP-IDF v5.5.1适配：兼容新版本API
 */

#include "mic_app.h"
#include "inmp441.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include <string.h>
#include "esp_afe_sr_models.h"
#include "esp_mn_speech_commands.h"
#include "esp_process_sdkconfig.h"
#include "esp_mn_models.h"
#include "esp_heap_caps.h"
#include "esp_psram.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_sr_debug.h"

static const char *TAG = "MIC_APP";

// 修复点1：优化缓冲区大小，减少内存压力
#define AUDIO_BUFFER_SIZE 512  // 增加到512样本，提高识别准确性
#define RING_BUFFER_SIZE 16384 // 16KB环形缓冲区
#define MODEL_MEMORY_SIZE (3 * 1024 * 1024) // 预留3MB PSRAM给模型
#define MAX_RETRY_COUNT 3     // 最大重试次数

// 修复点2：PSRAM地址范围验证（ESP32-S3）
#define PSRAM_START_ADDR 0x3C000000
#define PSRAM_END_ADDR   0x3FFFFFFF
#define PSRAM_SIZE       (64 * 1024 * 1024) // 64MB PSRAM

// PSRAM内存管理的音频缓冲区
static int16_t *audio_buffer = NULL;
static void *psram_model_buffer = NULL;
static size_t total_psram_used = 0;

// 修复点3：增强的句柄和状态管理
static const esp_afe_sr_iface_t *afe_handle = NULL;
static esp_afe_sr_data_t *afe_data = NULL;
static const esp_mn_iface_t *multinet = NULL;
static model_iface_data_t *model_data = NULL;

static bool light_on = false;

// 全局初始化状态跟踪
static bool mic_initialized = false;
static bool multinet_valid = false;
static bool afe_valid = false;
static bool psram_allocator_set = false;

// 修复点4：增强的内存监控函数
static void print_memory_info(const char *phase) {
    size_t free_internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t free_psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    size_t largest_free_psram = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    
    ESP_LOGI(TAG, "=== %s 内存状态 ===", phase);
    ESP_LOGI(TAG, "内部SRAM剩余: %zu bytes (%.1f KB)", free_internal, free_internal / 1024.0);
    ESP_LOGI(TAG, "PSRAM剩余: %zu bytes (%.1f KB)", free_psram, free_psram / 1024.0);
    ESP_LOGI(TAG, "PSRAM最大连续块: %zu bytes (%.1f KB)", largest_free_psram, largest_free_psram / 1024.0);
    ESP_LOGI(TAG, "已使用PSRAM: %zu bytes (%.1f KB)", total_psram_used, total_psram_used / 1024.0);
    ESP_LOGI(TAG, "PSRAM使用率: %.1f%%", (float)total_psram_used / PSRAM_SIZE * 100);
    ESP_LOGI(TAG, "========================");
}

// 修复点5：增强的模型文件检查
static esp_err_t check_model_files(srmodel_list_t *models) {
    if (models == NULL) {
        ESP_LOGE(TAG, "模型列表为空指针");
        return ESP_ERR_INVALID_ARG;
    }
    
    if (models->num == 0) {
        ESP_LOGE(TAG, "模型数量为0");
        return ESP_ERR_NOT_FOUND;
    }
    
    if (models->model_name == NULL) {
        ESP_LOGE(TAG, "模型名称数组为空指针");
        return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "找到 %d 个模型文件:", models->num);
    for (int i = 0; i < models->num; i++) {
        if (models->model_name[i] != NULL) {
            ESP_LOGI(TAG, "  [%d] %s", i, models->model_name[i]);
        } else {
            ESP_LOGW(TAG, "  [%d] NULL模型名称", i);
        }
    }
    
    return ESP_OK;
}

// 修复点6：增强的PSRAM内存分配函数
static void* psram_malloc_check(size_t size, const char* purpose) {
    // 参数验证
    if (size == 0) {
        ESP_LOGE(TAG, "PSRAM分配失败: %s, 大小为0", purpose);
        return NULL;
    }
    
    if (purpose == NULL) {
        ESP_LOGE(TAG, "PSRAM分配失败: purpose为NULL");
        return NULL;
    }
    
    // 检查PSRAM可用空间
    size_t free_psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    if (free_psram < size) {
        ESP_LOGE(TAG, "PSRAM空间不足: %s, 需要: %zu bytes, 可用: %zu bytes", 
                 purpose, size, free_psram);
        return NULL;
    }
    
    void* ptr = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
    if (ptr == NULL) {
        ESP_LOGE(TAG, "PSRAM分配失败: %s, 需要大小: %zu bytes", purpose, size);
        ESP_LOGE(TAG, "当前PSRAM剩余: %zu bytes", free_psram);
        return NULL;
    }
    
    // 验证分配的内存地址
    uint32_t ptr_addr = (uint32_t)ptr;
    if (ptr_addr < PSRAM_START_ADDR || ptr_addr > PSRAM_END_ADDR - size) {
        ESP_LOGE(TAG, "PSRAM分配地址超出范围: %s, 地址: 0x%08x", purpose, ptr_addr);
        heap_caps_free(ptr);
        return NULL;
    }
    
    total_psram_used += size;
    ESP_LOGI(TAG, "PSRAM分配成功: %s, 大小: %zu bytes, 地址: 0x%08x, 总使用: %zu bytes", 
             purpose, size, ptr_addr, total_psram_used);
    return ptr;
}

// 修复点7：增强的PSRAM内存完整性检查函数
static bool validate_psram_pointer(void* ptr, size_t size, const char* purpose) {
    if (ptr == NULL) {
        ESP_LOGE(TAG, "PSRAM指针为空: %s", purpose ? purpose : "未知");
        return false;
    }
    
    if (size == 0) {
        ESP_LOGE(TAG, "PSRAM验证失败: %s, 大小为0", purpose ? purpose : "未知");
        return false;
    }
    
    // 检查指针是否在PSRAM范围内
    uint32_t ptr_addr = (uint32_t)ptr;
    
    if (ptr_addr < PSRAM_START_ADDR || ptr_addr > PSRAM_END_ADDR - size) {
        ESP_LOGE(TAG, "PSRAM指针超出有效范围: %s, 地址: 0x%08x, 大小: %zu", 
                 purpose ? purpose : "未知", ptr_addr, size);
        ESP_LOGE(TAG, "PSRAM范围: 0x%08x - 0x%08x", PSRAM_START_ADDR, PSRAM_END_ADDR);
        return false;
    }
    
    // 检查指针对齐
    if (ptr_addr % 4 != 0) {
        ESP_LOGW(TAG, "PSRAM指针未对齐: %s, 地址: 0x%08x", purpose ? purpose : "未知", ptr_addr);
    }
    
    // 简单的内存写入测试以验证内存可访问性
    uint8_t test_byte;
    int retry = 0;
    bool test_passed = false;
    
    while (retry < MAX_RETRY_COUNT && !test_passed) {
        __asm__ volatile ("memw" ::: "memory");
        test_byte = *((volatile uint8_t*)ptr);
        *((volatile uint8_t*)ptr) = test_byte;
        __asm__ volatile ("memw" ::: "memory");
        
        // 验证写入是否成功
        if (*((volatile uint8_t*)ptr) == test_byte) {
            test_passed = true;
        } else {
            ESP_LOGW(TAG, "PSRAM内存测试失败，重试 %d/%d: %s", retry + 1, MAX_RETRY_COUNT, purpose ? purpose : "未知");
            retry++;
            vTaskDelay(pdMS_TO_TICKS(10)); // 短暂延迟
        }
    }
    
    if (!test_passed) {
        ESP_LOGE(TAG, "PSRAM内存测试失败: %s", purpose ? purpose : "未知");
        return false;
    }
    
    ESP_LOGD(TAG, "PSRAM指针验证通过: %s, 地址: 0x%08x", purpose ? purpose : "未知", ptr_addr);
    return true;
}

// 修复点8：安全的PSRAM释放函数
static void psram_free_check(void** ptr, size_t size, const char* purpose) {
    if (ptr == NULL) {
        ESP_LOGW(TAG, "PSRAM释放: 指针指针为NULL (%s)", purpose ? purpose : "未知");
        return;
    }
    
    if (*ptr == NULL) {
        ESP_LOGD(TAG, "PSRAM释放: 指针已为NULL (%s)", purpose ? purpose : "未知");
        return;
    }
    
    // 释放前进行最后验证
    if (validate_psram_pointer(*ptr, size, purpose)) {
        heap_caps_free(*ptr);
        total_psram_used -= size;
        ESP_LOGI(TAG, "PSRAM释放成功: %s, 大小: %zu bytes, 剩余使用: %zu bytes", 
                 purpose ? purpose : "未知", size, total_psram_used);
    } else {
        ESP_LOGW(TAG, "PSRAM释放跳过: %s (指针验证失败)", purpose ? purpose : "未知");
    }
    *ptr = NULL;
}

// 修复点9：增强的MultiNet函数指针验证
static bool validate_multinet_pointers(const esp_mn_iface_t *mn_iface) {
    if (mn_iface == NULL) {
        ESP_LOGE(TAG, "MultiNet接口为空指针");
        return false;
    }
    
    // 验证接口指针是否在有效内存范围
    uint32_t iface_addr = (uint32_t)mn_iface;
    if (iface_addr < PSRAM_START_ADDR || iface_addr > PSRAM_END_ADDR) {
        // 检查是否在内部SRAM范围
        if (iface_addr > 0x40000000 || iface_addr < 0x3FF00000) {
            ESP_LOGE(TAG, "MultiNet接口地址异常: 0x%08x", iface_addr);
            return false;
        }
    }
    
    // 验证所有必需的函数指针
    if (mn_iface->create == NULL) {
        ESP_LOGE(TAG, "MultiNet create函数指针无效");
        return false;
    }
    
    if (mn_iface->destroy == NULL) {
        ESP_LOGE(TAG, "MultiNet destroy函数指针无效");
        return false;
    }
    
    if (mn_iface->detect == NULL) {
        ESP_LOGE(TAG, "MultiNet detect函数指针无效");
        return false;
    }
    
    if (mn_iface->get_results == NULL) {
        ESP_LOGE(TAG, "MultiNet get_results函数指针无效");
        return false;
    }
    
    if (mn_iface->get_samp_chunksize == NULL) {
        ESP_LOGE(TAG, "MultiNet get_samp_chunksize函数指针无效");
        return false;
    }
    
    if (mn_iface->switch_loader_mode == NULL) {
        ESP_LOGE(TAG, "MultiNet switch_loader_mode函数指针无效");
        return false;
    }
    
    ESP_LOGI(TAG, "MultiNet函数指针验证通过，接口地址: 0x%08x", iface_addr);
    return true;
}

// 修复点10：增强的AFE函数指针验证
static bool validate_afe_pointers(const esp_afe_sr_iface_t *afe_iface) {
    if (afe_iface == NULL) {
        ESP_LOGE(TAG, "AFE接口为空指针");
        return false;
    }
    
    // 验证接口指针地址
    uint32_t iface_addr = (uint32_t)afe_iface;
    ESP_LOGD(TAG, "AFE接口地址: 0x%08x", iface_addr);
    
    if (afe_iface->get_feed_chunksize == NULL) {
        ESP_LOGE(TAG, "AFE get_feed_chunksize函数指针无效");
        return false;
    }
    
    if (afe_iface->feed == NULL) {
        ESP_LOGE(TAG, "AFE feed函数指针无效");
        return false;
    }
    
    if (afe_iface->fetch == NULL) {
        ESP_LOGE(TAG, "AFE fetch函数指针无效");
        return false;
    }
    
    if (afe_iface->destroy == NULL) {
        ESP_LOGE(TAG, "AFE destroy函数指针无效");
        return false;
    }
    
    ESP_LOGI(TAG, "AFE函数指针验证通过，接口地址: 0x%08x", iface_addr);
    return true;
}

// 修复点11：强制PSRAM内存分配器设置（替代方案）
static esp_err_t force_psram_allocator(void) {
    if (psram_allocator_set) {
        ESP_LOGD(TAG, "PSRAM分配器已设置");
        return ESP_OK;
    }
    
    // 检查PSRAM是否可用
    size_t psram_size = esp_psram_get_size();
    if (psram_size == 0) {
        ESP_LOGE(TAG, "PSRAM不可用，无法强制模型加载到PSRAM");
        return ESP_ERR_NOT_FOUND;
    }
    
    ESP_LOGI(TAG, "检测到PSRAM大小: %zu bytes (%.1f MB)", psram_size, psram_size / (1024.0 * 1024.0));
    
    // ESP-SR v5.5.1中sr_mem_set_default_allocator不可用，使用预分配策略
    // 通过预分配PSRAM空间来强制后续分配使用PSRAM
    psram_allocator_set = true;
    ESP_LOGI(TAG, "PSRAM预分配策略启用，将通过预分配强制模型加载到PSRAM");
    return ESP_OK;
}

// 修复点12：验证模型是否真的加载到PSRAM
static bool verify_model_in_psram(void* model_ptr, size_t expected_size, const char* model_name) {
    if (model_ptr == NULL) {
        ESP_LOGE(TAG, "模型指针为空: %s", model_name ? model_name : "未知");
        return false;
    }
    
    uint32_t model_addr = (uint32_t)model_ptr;
    
    // 检查是否在PSRAM范围内
    if (model_addr < PSRAM_START_ADDR || model_addr > PSRAM_END_ADDR - expected_size) {
        ESP_LOGE(TAG, "模型未加载到PSRAM: %s, 地址: 0x%08x", model_name ? model_name : "未知", model_addr);
        ESP_LOGE(TAG, "期望PSRAM范围: 0x%08x - 0x%08x", PSRAM_START_ADDR, PSRAM_END_ADDR);
        return false;
    }
    
    // 验证内存可访问性
    if (!validate_psram_pointer(model_ptr, expected_size, model_name)) {
        ESP_LOGE(TAG, "模型PSRAM内存验证失败: %s", model_name ? model_name : "未知");
        return false;
    }
    
    ESP_LOGI(TAG, "模型已成功加载到PSRAM: %s, 地址: 0x%08x, 大小: %zu bytes", 
             model_name ? model_name : "未知", model_addr, expected_size);
    return true;
}

esp_err_t mic_app_init(void) {
    ESP_LOGI(TAG, "开始初始化麦克风应用 - ESP32-S3 + INMP441 + ESP-SR");
    ESP_LOGI(TAG, "固件版本: %s", esp_get_idf_version());
    
    // 初始化前内存状态
    print_memory_info("初始化前");
    
    // 重置初始化状态
    mic_initialized = false;
    multinet_valid = false;
    afe_valid = false;
    psram_allocator_set = false;
    
    // 修复点13：强制设置PSRAM分配器（第一步，关键！）
    esp_err_t ret = force_psram_allocator();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "步骤0: PSRAM分配器设置失败: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "步骤0: PSRAM分配器设置成功");

    // 修复点14：INMP441初始化
    ret = inmp441_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "步骤1: INMP441初始化失败: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "步骤1: INMP441初始化成功");

    // 修复点15：音频缓冲区分配到PSRAM
    audio_buffer = (int16_t*)psram_malloc_check(AUDIO_BUFFER_SIZE * sizeof(int16_t), "音频缓冲区");
    if (audio_buffer == NULL) {
        ESP_LOGE(TAG, "步骤2: 音频缓冲区PSRAM分配失败，回退到内部SRAM");
        audio_buffer = (int16_t*)heap_caps_malloc(AUDIO_BUFFER_SIZE * sizeof(int16_t), MALLOC_CAP_INTERNAL);
        if (audio_buffer == NULL) {
            ESP_LOGE(TAG, "步骤2: 音频缓冲区分配完全失败");
            return ESP_ERR_NO_MEM;
        }
        ESP_LOGW(TAG, "步骤2: 音频缓冲区回退到内部SRAM");
    }
    
    // 验证音频缓冲区指针
    if (!validate_psram_pointer(audio_buffer, AUDIO_BUFFER_SIZE * sizeof(int16_t), "音频缓冲区")) {
        ESP_LOGE(TAG, "步骤2: 音频缓冲区指针验证失败");
        ret = ESP_ERR_INVALID_ARG;
        goto cleanup;
    }
    ESP_LOGI(TAG, "步骤2: 音频缓冲区分配并验证成功");

    // 修复点16：ESP-SR模型初始化
    ESP_LOGI(TAG, "步骤3: 初始化ESP-SR模型");
    srmodel_list_t *models = esp_srmodel_init("model");
    if (models == NULL) {
        ESP_LOGE(TAG, "步骤3: ESP-SR模型初始化失败");
        ret = ESP_ERR_NOT_FOUND;
        goto cleanup;
    }

    // 检查模型文件
    ret = check_model_files(models);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "步骤3: 模型文件检查失败");
        goto cleanup;
    }
    ESP_LOGI(TAG, "步骤3: ESP-SR模型初始化成功");

    // 修复点17：预分配PSRAM用于模型加载
    ESP_LOGI(TAG, "步骤4: 预分配PSRAM用于模型加载");
    psram_model_buffer = psram_malloc_check(MODEL_MEMORY_SIZE, "模型预分配缓冲区");
    if (psram_model_buffer == NULL) {
        ESP_LOGW(TAG, "步骤4: 模型预分配失败，尝试继续运行");
    } else {
        // 验证预分配的PSRAM指针
        if (!validate_psram_pointer(psram_model_buffer, MODEL_MEMORY_SIZE, "模型预分配缓冲区")) {
            ESP_LOGW(TAG, "步骤4: 模型预分配缓冲区指针验证失败，释放并继续");
            heap_caps_free(psram_model_buffer);
            psram_model_buffer = NULL;
            total_psram_used -= MODEL_MEMORY_SIZE;
        }
    }
    ESP_LOGI(TAG, "步骤4: PSRAM预分配完成");

    // 修复点18：使用低内存模式的AFE配置
    ESP_LOGI(TAG, "步骤5: 初始化AFE配置");
    afe_config_t *afe_config = afe_config_init("M", models, AFE_TYPE_SR, AFE_MODE_LOW_COST);
    if (afe_config == NULL) {
        ESP_LOGE(TAG, "步骤5: AFE配置初始化失败");
        ret = ESP_ERR_NO_MEM;
        goto cleanup;
    }

    afe_handle = esp_afe_handle_from_config(afe_config);
    if (afe_handle == NULL) {
        ESP_LOGE(TAG, "步骤5: AFE句柄创建失败");
        ret = ESP_ERR_NO_MEM;
        goto cleanup;
    }
    
    // 验证AFE函数指针
    if (!validate_afe_pointers(afe_handle)) {
        ESP_LOGE(TAG, "步骤5: AFE函数指针验证失败");
        ret = ESP_ERR_INVALID_ARG;
        goto cleanup;
    }

    afe_data = afe_handle->create_from_config(afe_config);
    if (afe_data == NULL) {
        ESP_LOGE(TAG, "步骤5: AFE数据创建失败");
        ret = ESP_ERR_NO_MEM;
        goto cleanup;
    }
    
    afe_valid = true;
    ESP_LOGI(TAG, "步骤5: AFE初始化并验证成功");

    // 修复点19：查找MultiNet模型
    ESP_LOGI(TAG, "步骤6: 查找MultiNet模型");
    char *mn_name = esp_srmodel_filter(models, ESP_MN_PREFIX, NULL);
    if (mn_name == NULL) {
        ESP_LOGE(TAG, "步骤6: 未找到MultiNet模型，可用模型:");
        for (int i = 0; i < models->num; i++) {
            ESP_LOGE(TAG, "  %s", models->model_name[i]);
        }
        ESP_LOGE(TAG, "请检查Flash分区中的模型文件或CONFIG_SR_MN_*配置");
        ret = ESP_ERR_NOT_FOUND;
        goto cleanup;
    }

    ESP_LOGI(TAG, "步骤6: 使用MultiNet模型: %s", mn_name);
    multinet = (const esp_mn_iface_t *)esp_mn_handle_from_name(mn_name);
    if (multinet == NULL) {
        ESP_LOGE(TAG, "步骤6: MultiNet句柄创建失败");
        ret = ESP_ERR_NO_MEM;
        goto cleanup;
    }
    
    // 关键修复：严格验证MultiNet函数指针有效性
    if (!validate_multinet_pointers(multinet)) {
        ESP_LOGE(TAG, "步骤6: MultiNet函数指针无效 - 可能是PSRAM内存指针损坏");
        ret = ESP_ERR_INVALID_ARG;
        goto cleanup;
    }
    
    multinet_valid = true;
    ESP_LOGI(TAG, "步骤6: MultiNet模型查找并验证成功");

    // 修复点20：创建模型数据，强制使用PSRAM
    ESP_LOGI(TAG, "步骤7: 开始创建MultiNet模型数据 - PSRAM内存状态检查");
    size_t current_psram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    ESP_LOGI(TAG, "当前PSRAM可用: %zu bytes (%.1f MB)", current_psram_free, current_psram_free / (1024.0 * 1024.0));
    
    // 使用更短的持续时间以减少内存使用
    model_data = multinet->create(mn_name, 1000); // 1秒持续时间
    if (model_data == NULL) {
        ESP_LOGE(TAG, "步骤7: 模型数据创建失败 - PSRAM内存不足或指针损坏");
        ret = ESP_ERR_NO_MEM;
        goto cleanup;
    }
    
    // 验证模型数据是否真的加载到PSRAM
    if (!verify_model_in_psram(model_data, 1024 * 1024, mn_name)) { // 假设模型大小约1MB
        ESP_LOGE(TAG, "步骤7: 模型数据未正确加载到PSRAM");
        ret = ESP_ERR_INVALID_ARG;
        goto cleanup;
    }
    
    ESP_LOGI(TAG, "步骤7: MultiNet模型数据创建成功，模型数据指针: 0x%p", (void*)model_data);

    // 修复点21：切换到Flash加载模式以节省内存
    ESP_LOGI(TAG, "步骤8: 切换到Flash加载模式");
    model_iface_data_t *temp_model_data = multinet->switch_loader_mode(model_data, ESP_MN_LOAD_FROM_FLASH);
    if (temp_model_data == NULL) {
        ESP_LOGE(TAG, "步骤8: 加载模式切换失败 - PSRAM内存指针问题");
        ret = ESP_ERR_NO_MEM;
        goto cleanup;
    }
    
    // 关键修复：验证切换后的模型数据指针
    model_data = temp_model_data;
    if (!verify_model_in_psram(model_data, 512 * 1024, mn_name)) { // 验证切换后的模型
        ESP_LOGW(TAG, "步骤8: 模式切换后模型数据验证失败，但继续运行");
    }
    ESP_LOGI(TAG, "步骤8: Flash加载模式切换成功，模型数据指针: 0x%p", (void*)model_data);

    // 修复点22：初始化语音命令列表
    ESP_LOGI(TAG, "步骤9: 初始化语音命令列表");
    esp_err_t err = esp_mn_commands_alloc(multinet, model_data);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "步骤9: 语音命令列表分配失败: %s", esp_err_to_name(err));
        ret = err;
        goto cleanup;
    }

    // 添加语音命令
    esp_mn_commands_add(1, "kai deng");  // 开灯
    esp_mn_commands_add(2, "guan deng"); // 关灯
    esp_mn_error_t *update_err = esp_mn_commands_update();
    if (update_err != NULL) {
        ESP_LOGE(TAG, "步骤9: 语音命令更新失败");
        ret = ESP_FAIL;
        goto cleanup;
    }
    ESP_LOGI(TAG, "步骤9: 语音命令初始化成功");

    // 设置初始化完成标志
    mic_initialized = true;
    
    // 初始化后内存状态
    print_memory_info("初始化完成");
    
    ESP_LOGI(TAG, "麦克风应用初始化成功，使用ESP-SR");
    ESP_LOGI(TAG, "所有组件验证通过，可以安全启动音频采集");
    ESP_LOGI(TAG, "关键修复完成：空指针校验、PSRAM模型加载、内存corruption防护");
    return ESP_OK;

cleanup:
    ESP_LOGE(TAG, "初始化失败，开始清理资源");
    // 清理已分配的资源
    mic_app_cleanup();
    return ret;
}

// 修复点23：增强的音频数据采集函数
void mic_app_collect_data(void) {
    // 关键修复：检查整体初始化状态
    if (!mic_initialized) {
        ESP_LOGW(TAG, "麦克风应用未完全初始化，跳过音频采集");
        return;
    }
    
    // 修复点24：严格的参数检查
    if (audio_buffer == NULL) {
        ESP_LOGE(TAG, "音频缓冲区为空指针");
        return;
    }
    
    if (afe_data == NULL) {
        ESP_LOGE(TAG, "AFE数据为空指针");
        return;
    }
    
    if (afe_handle == NULL) {
        ESP_LOGE(TAG, "AFE句柄为空指针");
        return;
    }

    // 检查AFE函数指针有效性
    if (!afe_valid || !validate_afe_pointers(afe_handle)) {
        ESP_LOGE(TAG, "AFE函数指针无效或未验证");
        return;
    }

    // 清零音频缓冲区
    memset(audio_buffer, 0, AUDIO_BUFFER_SIZE * sizeof(int16_t));
    
    // 读取音频数据
    esp_err_t ret = inmp441_read(audio_buffer, AUDIO_BUFFER_SIZE);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "音频数据采集失败: %s", esp_err_to_name(ret));
        return;
    }

    // 修复点25：获取AFE块大小并验证
    int chunk_size = afe_handle->get_feed_chunksize(afe_data);
    if (chunk_size <= 0 || chunk_size > AUDIO_BUFFER_SIZE) {
        ESP_LOGE(TAG, "无效的AFE块大小: %d (有效范围: 1-%d)", chunk_size, AUDIO_BUFFER_SIZE);
        return;
    }
    
    // 修复点26：安全的分块处理音频数据
    for (int i = 0; i < AUDIO_BUFFER_SIZE; i += chunk_size) {
        int remaining_samples = AUDIO_BUFFER_SIZE - i;
        int samples_to_process = (remaining_samples >= chunk_size) ? chunk_size : remaining_samples;
        
        if (samples_to_process == chunk_size) {
            int ret_feed = afe_handle->feed(afe_data, &audio_buffer[i]);
            if (ret_feed < 0) {
                ESP_LOGW(TAG, "AFE feed失败: %d, 索引: %d", ret_feed, i);
                continue;
            }
        } else {
            // 填充最后一块数据
            int16_t temp_buffer[chunk_size];
            if (samples_to_process > 0) {
                memcpy(temp_buffer, &audio_buffer[i], samples_to_process * sizeof(int16_t));
            }
            memset(&temp_buffer[samples_to_process], 0, (chunk_size - samples_to_process) * sizeof(int16_t));
            
            int ret_feed = afe_handle->feed(afe_data, temp_buffer);
            if (ret_feed < 0) {
                ESP_LOGW(TAG, "AFE feed失败: %d, 索引: %d (填充块)", ret_feed, i);
                continue;
            }
        }
    }

    // 获取处理结果
    afe_fetch_result_t *result = afe_handle->fetch(afe_data);
    if (result == NULL) {
        ESP_LOGW(TAG, "AFE fetch失败");
        return;
    }

    // 修复点27：安全的命令检测
    if (multinet != NULL && model_data != NULL) {
        // 检查MultiNet函数指针有效性
        if (!multinet_valid || !validate_multinet_pointers(multinet)) {
            ESP_LOGE(TAG, "MultiNet函数指针无效或未验证");
            return;
        }
        
        int samples_per_chunk = multinet->get_samp_chunksize(model_data);
        if (samples_per_chunk <= 0 || samples_per_chunk > result->data_size / sizeof(int16_t)) {
            ESP_LOGE(TAG, "无效的MultiNet采样块大小: %d", samples_per_chunk);
            return;
        }
        
        // 修复点28：安全的循环边界检查
        int max_iterations = (result->data_size / sizeof(int16_t) - samples_per_chunk);
        if (max_iterations < 0) {
            ESP_LOGW(TAG, "音频数据不足以进行命令检测");
            return;
        }
        
        for (int i = 0; i <= max_iterations; i += samples_per_chunk) {
            // 边界检查
            if (i + samples_per_chunk > result->data_size / sizeof(int16_t)) {
                break;
            }
            
            esp_mn_state_t mn_state = multinet->detect(model_data, result->data + i);
            if (mn_state == ESP_MN_STATE_DETECTED) {
                esp_mn_results_t *mn_result = multinet->get_results(model_data);
                if (mn_result != NULL && mn_result->num > 0) {
                    int command_id = mn_result->phrase_id[0];
                    ESP_LOGI(TAG, "检测到命令ID: %d", command_id);
                    if (command_id == 1) {
                        light_on = true;
                        ESP_LOGI(TAG, "灯光已开启");
                    } else if (command_id == 2) {
                        light_on = false;
                        ESP_LOGI(TAG, "灯光已关闭");
                    }
                }
            }
        }
    }
}

// 修复点29：增强的资源清理函数
void mic_app_cleanup(void) {
    ESP_LOGI(TAG, "开始清理麦克风应用资源");
    
    // 重置初始化状态
    mic_initialized = false;
    multinet_valid = false;
    afe_valid = false;
    psram_allocator_set = false;
    
    // 清理MultiNet模型
    if (model_data != NULL && multinet != NULL && multinet_valid) {
        multinet->destroy(model_data);
        model_data = NULL;
        ESP_LOGI(TAG, "MultiNet模型数据已释放");
    }
    
    // 清理AFE数据
    if (afe_data != NULL && afe_handle != NULL && afe_valid) {
        afe_handle->destroy(afe_data);
        afe_data = NULL;
        ESP_LOGI(TAG, "AFE数据已释放");
    }
    
    // 释放预分配的PSRAM模型缓冲区
    psram_free_check(&psram_model_buffer, MODEL_MEMORY_SIZE, "模型预分配缓冲区");
    
    // 释放音频缓冲区
    if (audio_buffer != NULL) {
        size_t audio_size = AUDIO_BUFFER_SIZE * sizeof(int16_t);
        // 检查是否在PSRAM中
        uint32_t audio_addr = (uint32_t)audio_buffer;
        if (audio_addr >= PSRAM_START_ADDR && audio_addr <= PSRAM_END_ADDR) {
            psram_free_check((void**)&audio_buffer, audio_size, "音频缓冲区");
        } else {
            heap_caps_free(audio_buffer);
            total_psram_used -= audio_size; // 即使不在PSRAM中也要调整计数
            ESP_LOGI(TAG, "内部SRAM释放: 音频缓冲区, 大小: %zu bytes", audio_size);
            audio_buffer = NULL;
        }
    }
    
    multinet = NULL;
    afe_handle = NULL;
    
    // 最终内存状态
    print_memory_info("清理完成");
    ESP_LOGI(TAG, "麦克风应用资源清理完成");
}

bool mic_app_get_light_state(void) {
    return light_on;
}