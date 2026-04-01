# ESP32-S3 iOS Style Watch Face

基于 ESP32-S3 和 ST7735 128x160 SPI TFT 屏幕的 iOS 风格智能手表表盘。

## 硬件

| 项目 | 型号 |
|------|------|
| 开发板 | ESP32-S3-DevKitC-1（N16R8，实际无 PSRAM 使用） |
| 屏幕 | 1.8寸 ST7735 TFT 彩屏，128x160 分辨率，SPI 接口 |
| 通信 | 4线 SPI（无 MISO），硬件 SPI 驱动 |

## 接线

| 屏幕引脚 | ESP32-S3 引脚 | 说明 |
|----------|--------------|------|
| GND | GND | 电源地 |
| VDD | 3.3V | 电源正 |
| BLK | GPIO4 | 背光控制 |
| SCL | GPIO12 | SPI 时钟 (SCLK) |
| SDA | GPIO11 | SPI 数据 (MOSI) |
| CS | GPIO10 | 片选 |
| DC | GPIO9 | 数据/命令选择 |
| RST | GPIO8 | 复位 |

## 功能

- iOS 风格时钟表盘（大数字时间 + 秒弧动画 + 进度条）
- 中文星期和日期显示（周X + X月X日）
- WiFi 自动连接 + NTP 时间同步（阿里云 NTP 服务器）
- 秒弧进度环 + 底部进度条动画
- 状态栏（WiFi 图标 + 电池图标）
- 纯 SPI 直接驱动 ST7735，不依赖 TFT_eSPI 库

## 开发环境

- **框架**: PlatformIO + Arduino
- **平台**: Espressif32 (ESP32-S3)
- **编译**: `pio run -t upload`
- **监视**: `pio device monitor -b 115200`

## WiFi 配置

修改 `src/main.cpp` 中的 WiFi 信息：

```c
#define WIFI_SSID "你的WiFi名"
#define WIFI_PASSWORD "你的WiFi密码"
```

## 项目结构

```
ESP32_IOS_Watch/
├── platformio.ini          # PlatformIO 配置
├── sdkconfig.defaults      # ESP32 sdkconfig（禁用 PSRAM）
├── build_copy.py           # 构建前脚本（修复 PSRAM 配置）
└── src/
    └── main.cpp            # 主程序（表盘 + SPI 驱动 + WiFi + NTP）
```

## 注意事项

- 本项目针对 **无 PSRAM** 的 ESP32-S3 开发板，如果板子有 PSRAM 需调整 sdkconfig
- 屏幕模块使用 ST7735 驱动，列偏移设为 0（如显示偏移需调整 `tftSetAddrWindow` 中的偏移值）
- WiFi 连接后 SPI 总线会被影响，代码中已处理自动重新初始化
