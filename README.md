# 绿脉精灵 · GreenPothos

> 基于 ESP32-S3 的智能植物陪伴电子宠物 —— 让多肉"会说话"。

绿脉精灵是一台离线运行的桌面植物宠物：它用光照、温湿度、土壤水分和姿态传感器感知环境，把植物的"状态"翻译成 6 种生动表情、蜂鸣器音效和一句句拟人化提示，并通过一块 1.54 寸圆角彩屏与主人互动。所有计算与数据都留在设备本地，不依赖网络。

项目为 2026 年个性化实践Ⅱ课程作品，本仓库开源的是 v1.0 固件源码（PlatformIO 工程）。

---

## 功能特性

- **开机仪式感**：`绿脉精灵 v1.0` 标题与 7 秒进度条 → 圆脸逐渐浮现 → "你好，主人" 与眨眼笑脸，全程不可跳过。
- **6 种手绘表情**：开心 `HAPPY`、缺水 `THIRSTY`、暴晒/闷热 `BURNT`、惬意 `COZY`、睡眠 `SLEEP`、眩晕 `DIZZY`，全部由 LovyanGFX 实时绘制，带腮红呼吸、泪滴、汗滴、鼻泡、Zzz、螺旋眼等小动画。
- **传感器接管情绪**：
  - 花盆被剧烈摇晃/倾斜 → 眩晕
  - 环境过暗 → 睡觉（背光降到 5%，蜂鸣器静音）
  - 强光暴晒或高温高湿"蒸桑拿" → 中暑
  - 土壤干旱 → 缺水
- **三页 UI**：主界面（表情 + 心情值 + 时钟）↔ 体检报告（温/湿/光/土四项指标）↔ 24h 回顾（四色柱状图），单击按键循环切换。
- **物理互动**：轻晃花盆会脸红（`>///<`），连续两次晃动触发"可爱"判定；按键有 2.5 kHz 短促提示音。
- **声音反馈**：无源蜂鸣器演奏缺水、中暑、眩晕、点击四种提示旋律，非阻塞播放。
- **心情值**：综合土壤、温度、光照、湿度四项，每 10 秒更新一次（60 个样本滑动平均），主界面以爱心百分比显示。
- **本地边缘计算**：无 Wi-Fi / 云端依赖；每 5 秒通过串口输出一行 JSON 遥测数据，方便上位机采集。

## 硬件清单

| 模块 | 型号 | 接口 | 说明 |
|---|---|---|---|
| 主控 | ESP32-S3（N16R8） | — | 双核 240 MHz，16 MB Flash + 8 MB PSRAM |
| 显示屏 | 1.54" ST7789 | SPI | 240×240 IPS，PWM 背光 |
| 光照 | BH1750 | I²C0 | 0–65535 lx，地址 `0x23` |
| 温湿度 | SHT30 | I²C1-A | ±0.3 °C / ±2 %RH，地址 `0x44` |
| 姿态 | MPU6050 | I²C1-B | 三轴加速度计，地址 `0x68` |
| 土壤水分 | 电容式土壤传感器 | ADC | 模拟输出，12-bit 采样 |
| 交互 | 轻触按键 + 无源蜂鸣器 | GPIO / LEDC | 单击切页、蜂鸣提示 |

> 元件成本约 70 元（按课程报告中的批量参考价）。

## 引脚接线

| 功能 | GPIO | 备注 |
|---|---|---|
| TFT SCLK | 12 | SPI3 |
| TFT MOSI | 11 | SPI3 |
| TFT DC | 9 | |
| TFT CS | 8 | |
| TFT RST | 10 | |
| TFT BL | 21 | LEDC CH0，PWM 调光 |
| 蜂鸣器 | 14 | LEDC CH1，2.5 kHz |
| 按键 | 7 | `INPUT_PULLUP`，按下为低 |
| 土壤传感器 | 4 | ADC1_CH3 |
| BH1750 SDA / SCL | 1 / 2 | `Wire`（I²C0） |
| SHT30 SDA / SCL | 16 / 15 | `Wire1`（I²C1-A） |
| MPU6050 SDA / SCL | 48 / 47 | `Wire1`（I²C1-B） |

SHT30 与 MPU6050 共用 `Wire1` 控制器但使用不同物理引脚，固件通过 `Wire1.end()` / `Wire1.begin()` 热切换，避免地址冲突与单点故障。

## 系统架构

```mermaid
flowchart LR
    subgraph 感知
        BH1750[BH1750 光照] -->|I2C0 GPIO1/2| MCU
        SHT30[SHT30 温湿度] -->|I2C1 GPIO16/15| MCU
        MPU[MPU6050 姿态] -->|I2C1 GPIO48/47| MCU
        SOIL[土壤水分] -->|ADC GPIO4| MCU
        BTN[按键] -->|GPIO7| MCU
    end
    MCU[ESP32-S3] -->|SPI3| TFT[ST7789 240×240]
    MCU -->|LEDC PWM| BUZ[无源蜂鸣器]
    MCU -->|USB Serial 115200| PC[串口 JSON 遥测]
```

固件采用**单主循环 + `millis()` 非阻塞调度**：

| 任务 | 周期 |
|---|---|
| 表情/界面渲染 | 33 ms（约 30 FPS，离屏 Sprite 防闪烁） |
| 姿态采样 | 100 ms |
| 传感器采样与情绪判定 | 500 ms |
| 心情值计算 | 10 s |
| 历史记录 | 1 h |
| 串口 JSON | 5 s |

动画渲染与传感器采集互不阻塞，避免了 `delay()` 带来的卡顿。

### 情绪优先级

传感器接管顺序（高 → 低）：

```
剧烈倾斜 > 环境过暗 > 强光暴晒 > 高温高湿 > 土壤干旱 > 用户默认表情
```

任一传感器初始化失败会被单独标记，UI 自动降级，不影响其余功能。

## 构建与烧录

需要 [PlatformIO](https://platformio.org/)（VSCode 插件或 CLI）。

```bash
# 编译
pio run

# 烧录（ESP32-S3 开发板）
pio run -t upload

# 查看串口日志（115200）
pio device monitor -b 115200
```

`platformio.ini` 已按 **ESP32-S3 N16R8 + OPI PSRAM** 配置。若使用其他型号，请调整 `board_build.psram_type` / `board_build.arduino.memory_type`；屏幕与传感器引脚定义集中在 `src/main.cpp` 顶部的宏中。

依赖库（PlatformIO 自动安装）：

- `lovyan03/LovyanGFX`
- `claws/BH1750`
- `adafruit/Adafruit SHT31 Library`
- `adafruit/Adafruit BusIO`
- `adafruit/Adafruit MPU6050`

## 项目结构

```
GreenPothos/
├── platformio.ini      # 开发板、PSRAM、依赖库配置
├── src/
│   └── main.cpp        # 全部固件逻辑（约 20 KB）
└── README.md
```

`main.cpp` 按课程原型的方式集中在单文件中，主要包含：

- `LGFX` 显示驱动配置与启动动画
- `readSensors()` / `readMPU()` / `shtRead()` 传感器读取
- `applySensorOverride()` 情绪接管状态机
- `dEmo()` 六种表情绘制
- `drawMain()` / `drawDetail()` / `drawHistory()` 三页 UI
- `calcMood()` 心情值、`recordHistory()` 环形缓冲

## 串口遥测

设备每 5 秒输出一行 JSON：

```json
{"lux":320,"temp":24.6,"humi":58,"soil":1780,"accX":0.1,"accY":-0.2,"mood":86}
```

> 注意：24h 历史缓冲位于 RAM，上电时用模拟曲线初始化，断电后丢失；运行满 24 小时后才是完整的真实数据。

## 已知限制与后续方向

- 历史数据仅存 RAM，可增加 EEPROM / SD 卡持久化；
- 仅一个按键，可扩展触摸、语音或手机 App；
- 当前无联网能力，可加入 Wi-Fi 上报与 OTA；
- 可扩展土壤养分、空气质量等传感器，或加入本地 AI 预测。

## 说明

本项目为课程实践作品，代码开源供学习与交流参考。课程报告、答辩 PPT 等材料不在本仓库中。
