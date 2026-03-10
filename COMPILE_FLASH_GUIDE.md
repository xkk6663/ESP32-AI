# ESP32-S3 + INMP441 + ESP-SR 语音识别项目编译烧录指南

## 项目概述

本项目修复了ESP32-S3 + INMP441 + ESP-SR语音识别应用中的关键问题：
- 空指针调用导致的Guru Meditation Error
- PSRAM模型加载问题
- 内存corruption
- 初始化逻辑缺陷
- ESP-IDF v5.5.1兼容性

## 硬件配置

### ESP32-S3 开发板
- CPU: ESP32-S3 (双核 Xtensa LX7)
- PSRAM: 8MB Octal SPIRAM
- Flash: 16MB
- 工作频率: 240MHz

### INMP441 麦克风连接
```
INMP441    ESP32-S3
GND        GND
VDD        3.3V
SCK        GPIO5  (I2S BCLK)
WS         GPIO4  (I2S WS/LRCK)
SD         GPIO6  (I2S DIN)
L/R        GND    (选择左声道)
```

### LED连接 (可选)
```
LED    ESP32-S3
+      GPIO48
-      GND
```

## 软件环境

### 必需工具
- ESP-IDF v5.5.1
- Python 3.8+
- CMake 3.16+
- Ninja 1.10+

### 环境变量设置
```bash
# 设置ESP-IDF环境
export IDF_PATH=~/esp/esp-idf-v5.5.1
export PATH=$IDF_PATH/tools:$PATH

# 或使用esp-idf-env脚本
source ~/esp/esp-idf-v5.5.1/export.sh
```

## 编译步骤

### 1. 清理项目
```bash
cd /home/kkk/esp32/ESP32/AI-led
idf.py fullclean
```

### 2. 配置项目
```bash
# 打开配置菜单
idf.py menuconfig

# 关键配置项检查：
# 1. ESP32-S3配置
#    - Target: ESP32-S3
#    - CPU frequency: 240MHz
#    - Flash size: 16MB
#    - PSRAM: Enabled (OPI mode, 80MHz)

# 2. ESP-SR配置
#    - ESP Speech Recognition -> Enable
#    - WakeNet9s: nihaoxiaozhi
#    - MultiNet5: multinet5_recognition_quant8
#    - Model location: In Flash
#    - AFE mode: Low cost

# 3. PSRAM配置
#    - Component config -> ESP PSRAM
#      - SPI RAM config: Enabled
#      - Mode: Octal SPI
#      - Speed: 80MHz
#      - Try to allocate memories of WiFi and LWIP in SPIRAM firstly: Enabled
```

### 3. 编译项目
```bash
# 完整编译
idf.py build

# 或者详细编译查看所有信息
idf.py build -v
```

### 4. 检查编译输出
编译成功后应该看到：
```
Project built successfully.
To flash, run 'idf.py flash' or 'idf.py flash -p <PORT>'
```

## 烧录步骤

### 1. 连接设备
- 使用USB-C线连接ESP32-S3开发板
- 确认设备端口：`ls /dev/ttyUSB*` 或 `ls /dev/ttyACM*`

### 2. 烧录固件
```bash
# 自动检测端口并烧录
idf.py flash

# 或指定端口
idf.py flash -p /dev/ttyUSB0

# 或擦除后重新烧录
idf.py flash --erase-all
```

### 3. 监控串口输出
```bash
# 查看启动日志
idf.py monitor

# 或指定波特率
idf.py monitor -p /dev/ttyUSB0 -b 115200

# 烧录并立即监控
idf.py flash monitor
```

## 验证步骤

### 1. 启动验证

#### 预期启动日志
```
I (xxx) MIC_APP: 开始初始化麦克风应用 - ESP32-S3 + INMP441 + ESP-SR
I (xxx) MIC_APP: 固件版本: v5.5.1
I (xxx) MIC_APP: === 初始化前 内存状态 ===
I (xxx) MIC_APP: 内部SRAM剩余: xxx bytes (xx.x KB)
I (xxx) MIC_APP: PSRAM剩余: xxx bytes (xx.x KB)
I (xxx) MIC_APP: PSRAM最大连续块: xxx bytes (xx.x KB)
I (xxx) MIC_APP: 已使用PSRAM: 0 bytes (0.0 KB)
I (xxx) MIC_APP: PSRAM使用率: 0.0%
I (xxx) MIC_APP: ========================
I (xxx) MIC_APP: 步骤0: PSRAM分配器设置成功
I (xxx) MIC_APP: 步骤1: INMP441初始化成功
I (xxx) MIC_APP: 步骤2: 音频缓冲区分配并验证成功
I (xxx) MIC_APP: 步骤3: ESP-SR模型初始化成功
I (xxx) MIC_APP: 找到 X 个模型文件:
I (xxx) MIC_APP:   [0] mn5q8_cn
I (xxx) MIC_APP: 步骤4: PSRAM预分配完成
I (xxx) MIC_APP: 步骤5: AFE初始化并验证成功
I (xxx) MIC_APP: 步骤6: 使用MultiNet模型: mn5q8_cn
I (xxx) MIC_APP: 步骤6: MultiNet模型查找并验证成功
I (xxx) MIC_APP: 步骤7: MultiNet模型数据创建成功，模型数据指针: 0x3Cxxxxxx
I (xxx) MIC_APP: 模型已成功加载到PSRAM: mn5q8_cn, 地址: 0x3Cxxxxxx, 大小: 1048576 bytes
I (xxx) MIC_APP: 步骤8: Flash加载模式切换成功，模型数据指针: 0x3Cxxxxxx
I (xxx) MIC_APP: 步骤9: 语音命令初始化成功
I (xxx) MIC_APP: === 初始化完成 内存状态 ===
I (xxx) MIC_APP: 内部SRAM剩余: xxx bytes (xx.x KB)
I (xxx) MIC_APP: PSRAM剩余: xxx bytes (xx.x KB)
I (xxx) MIC_APP: PSRAM最大连续块: xxx bytes (xx.x KB)
I (xxx) MIC_APP: 已使用PSRAM: xxx bytes (xx.x KB)
I (xxx) MIC_APP: PSRAM使用率: xx.x%
I (xxx) MIC_APP: ========================
I (xxx) MIC_APP: 麦克风应用初始化成功，使用ESP-SR
I (xxx) MIC_APP: 所组件验证通过，可以安全启动音频采集
I (xxx) MIC_APP: 关键修复完成：空指针校验、PSRAM模型加载、内存corruption防护
```

### 2. PSRAM验证

#### 检查模型地址
模型数据应该加载到PSRAM地址范围：`0x3C000000 - 0x3FFFFFFF`

#### 验证命令
```bash
# 在串口监控中查看内存信息
# 模型应该显示地址为0x3C开头
```

### 3. 语音识别测试

#### 测试命令
- "kai deng" (开灯) - 应该检测到命令ID: 1
- "guan deng" (关灯) - 应该检测到命令ID: 2

#### 预期识别日志
```
I (xxx) MIC_APP: 检测到命令ID: 1
I (xxx) MIC_APP: 灯光已开启

# 或

I (xxx) MIC_APP: 检测到命令ID: 2
I (xxx) MIC_APP: 灯光已关闭
```

## 故障排除

### 1. 编译错误

#### 头文件找不到
```bash
# 检查ESP-SR组件是否正确安装
ls managed_components/espressif__esp-sr/

# 重新安装ESP-SR组件
idf.py reconfigure
```

#### 内存不足错误
```bash
# 减少模型内存使用
# 在menuconfig中：
# ESP Speech Recognition -> AFE mode: Low cost
# ESP Speech Recognition -> Model memory duration: 1000ms
```

### 2. 烧录错误

#### 端口权限问题
```bash
# 添加用户到dialout组
sudo usermod -a -G dialout $USER
# 重新登录后生效
```

#### 烧录失败
```bash
# 手动进入下载模式
# 按住BOOT键，按一下RESET键，然后松开BOOT键
idf.py flash --erase-all
```

### 3. 运行时错误

#### Guru Meditation Error
如果仍然出现崩溃，检查：
1. PSRAM是否正确初始化
2. 模型文件是否存在
3. 内存分配是否成功

#### PSRAM验证失败
```bash
# 检查PSRAM配置
idf.py menuconfig
# Component config -> ESP PSRAM -> 确保已启用
```

#### 语音识别不工作
1. 检查麦克风连接
2. 检查I2S配置
3. 检查音频采样率设置
4. 调整语音识别阈值

## 性能优化

### 1. 内存优化
- 使用PSRAM存储音频缓冲区
- 减少模型持续时间
- 启用Flash加载模式

### 2. CPU优化
- 设置CPU频率为240MHz
- 启用双核处理
- 优化任务优先级

### 3. 实时性优化
- 使用高优先级任务处理音频
- 减少日志输出级别
- 优化中断处理

## 调试技巧

### 1. 详细日志
```c
// 在代码中添加更多调试信息
ESP_LOGD(TAG, "详细调试信息");
ESP_LOGV(TAG, "更详细的调试信息");
```

### 2. 内存监控
```bash
# 在menuconfig中启用内存调试
# Component config -> Heap memory debugging -> Enable
```

### 3. 性能分析
```bash
# 启用性能监控
idf.py monitor --print-filter "MIC_APP"
```

## 核心修复说明

### 1. 空指针修复
- 严格验证所有句柄和函数指针
- 添加多层NULL检查
- 实现安全内存访问

### 2. PSRAM模型加载
- 预分配PSRAM空间强制模型加载
- 验证模型地址在PSRAM范围内
- 实现PSRAM内存完整性检查

### 3. 内存corruption防护
- 边界检查和缓冲区保护
- 安全的内存分配和释放
- 内存访问验证

### 4. 初始化逻辑
- 分步骤初始化和验证
- 详细的错误处理和清理
- 状态跟踪和恢复

这些修复确保了系统的稳定性和可靠性，解决了Guru Meditation Error和PSRAM相关的问题。