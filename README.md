# ATK-DNESP32S3 Real-Time Audio DSP Workstation & Wireless Oscilloscope

面向 **正点原子 ATK-DNESP32S3 开发板 (ATK-MWS3S N16R8: 16MB Flash + 8MB Octal PSRAM)** 的高难度双核实时音频 DSP 工作站与电脑端无线示波器同步系统（基于 **ESP-IDF v5.x**）。

---

## 一、核心工程亮点

1. **双核异构硬实时架构 (Dual-Core FreeRTOS)**
   - **Core 1 (优先级 20，硬实时音频核)**：运行全双工 I2S0 DMA（32 kHz / 16-bit 立体声，256 采样/帧 = 8.0 ms 超低延迟），热循环 **零动态内存分配**，完成滤波、音效、合成、512 点 FFT 与自相关基频测频。
   - **Core 0 (UI + 传感器 + 网络 + 存储核)**：240×240 SPI2 DMA 双缓冲刷屏、Wi-Fi SoftAP + 二进制 WebSocket 推流（680 字节/帧）、50Hz 多传感器融合与 PSRAM 异步 WAV 录制。
2. **自研实时音频 DSP 引擎 (`components/dsp_engine`)**
   - 512 点原地 Radix-2 FFT + Hann 窗 + 32 频段对数谱（带重力下落峰值保持）+ 128 频点伪彩色声谱瀑布图
   - 滞回上升沿过零触发示波器（波形相位锁定）+ 首峰归一化自相关 + 三点抛物线插值音高检测（440 Hz 实测误差 < 0.5 Hz，输出音名如 `A4`）
   - RBJ 双二阶参数均衡 IIR 滤波器（Bypass / LPF / HPF / BPF / Notch）+ 实时伯德图幅频曲线渲染
   - 音效链：噪声门 (Noise Gate) → 滤波器 → 环形调制变声 (Robot RingMod) → Bitcrusher 粗粒化 → **8MB PSRAM 循环延迟混响线 (最长 1 秒)** → 软削波限幅器 (Soft Limiter)
   - 内置多波形/2-OP FM 合成器 + 16 步琶音音序器（开箱即响、零啸叫）
3. **全板载外设多模态交互**
   - **QMA6100P 三轴加速度计**：左右翻滚角实时扫频滤波截止频率，前后俯仰角控制合成器弯音（Pitch Bend）
   - **AP3216C 光感/接近传感器**：手掌靠近非接触式一键静音（防啸叫安全手势）
   - **RV1 蓝色电位器 (ADC1_CH7 / GPIO8)**：实时平滑调节输出增益
   - **XL9555 四按键 (KEY0~KEY3)**：支持短按/长按切视图、切音源、切音效与 TF 卡录放
4. **电脑端双向同步生态**
   - **嵌入式网页示波器控制台**：电脑连上开发板 Wi-Fi `ATK-DSP-Studio`（密码 `12345678`），浏览器打开 `http://192.168.4.1`，即可看实时荧光示波器、FFT 频谱、滚动瀑布图、远程滑块调参以及一键下载 TF 卡 WAV 录音。
   - **电脑端 Python 同步脚本 (`pc_client/dsp_sync_studio.py`)**：自动同步 TF 卡所有 WAV 录音文件到电脑，或将实时 WebSocket 遥测流记录为 CSV 供 MATLAB/Python 离线分析。

---

## 二、硬件检查与跳线确认（重要）

烧录前请核对正点原子 DNESP32S3 开发板上的两个跳线帽：
- **P5 排针**：用跳线帽短接 **`IO_SEL` 与 `LCD_DC`**（使 `GPIO40` 驱动 1.3 寸 SPI LCD 的 DC/WR 脚；你照片中已正确短接）。
- **P3 排针**：如需用蓝色电位器 RV1 调节增益，请短接 **`AIN` 与 `RV1`**（连接到 `GPIO8 / ADC1_CH7`）。
- **USB 接口**：将 Type-C 数据线插入板载 **USB-UART** 口（丝印靠近 `ATK MODULE` 的左侧 Type-C，或使用右侧原生 USB 烧录）。
- **防啸叫提示**：`MIC-FX` 实时麦克风变声模式建议插入 3.5mm 耳机到绿色 `PHONE` 接口监听；默认开机为 `SYNTH` 合成器模式，可直接通过板载喇叭出声。

### 引脚映射总览（已对照正点原子官方 IDF V1.6 指南核验）

| 外设 | 接口/地址 | 引脚分配 |
| :--- | :--- | :--- |
| 状态 LED | GPIO | `IO1`（低电平点亮） |
| 共享 I2C0 | 400 kHz | `SDA=IO41`, `SCL=IO42` |
| XL9555 扩展 IO | I2C `0x20` | `KEY0..3=P17..P14`, `SPK_EN=P02(低有效)`, `BEEP=P03(低有效)`, `SLCD_RST=P12`, `SLCD_PWR=P13` |
| ES8388 音频 CODEC | I2C `0x10` + I2S0 | `MCLK=IO3`, `BCK=IO46`, `WS=IO9`, `DOUT=IO10`, `DIN=IO14` |
| 1.3寸 ST7789 IPS 屏 | SPI2 (40 MHz) | `SCK=IO12`, `MOSI=IO11`, `CS=IO21`, `DC=IO40`, `RST/BL=XL9555` |
| MicroSD / TF 卡 | SPI2 (共享总线) | `SCK=IO12`, `MOSI=IO11`, `MISO=IO13`, `CS=IO2` |
| QMA6100P 三轴加速度计 | I2C `0x12` | 挂在 I2C0 (`IO41/IO42`) |
| AP3216C 光感/接近 | I2C `0x1E` | 挂在 I2C0 (`IO41/IO42`) |
| RV1 电位器 | ADC1_CH7 | `IO8`（经 P3 跳线帽） |

---

## 三、电脑端编译与一键烧录（ESP-IDF v5.x）

在电脑上打开 **ESP-IDF Terminal / PowerShell**（推荐 ESP-IDF v5.2 ~ v5.5，也兼容 v5.0/v5.1）：

```bash
cd atk_dsp_studio
idf.py set-target esp32s3
idf.py build
# 将 COMx 替换为你电脑识别到的串口号（Linux/macOS 为 /dev/ttyUSB0 或 /dev/ttyACM0）
idf.py -p COMx flash monitor
```

---

## 四、按键与传感器操作说明

| 操作 | 功能 |
| :--- | :--- |
| **KEY0 短按** | 切换 5 个 LCD 仪表视图：`示波器+FFT` → `瀑布图` → `滤波器伯德图+传感器` → `16步合成器` → `Wi-Fi/SD同步页` |
| **KEY1 短按** | 切换音源模式（`MIC分析仪` / `MIC实时音效` / `内置合成器`）；在合成器页切换波形（正弦/锯齿/方波/三角/FM） |
| **KEY1 长按** | 开启/关闭 **QMA6100P 体感倾斜调制** |
| **KEY2 短按** | 循环切换 6 套实时 DSP 音效预设（Clean / Echo / Robot / Bitcrusher / Phone BPF / Space Verb） |
| **KEY2 长按** | 主输出一键静音/取消静音 |
| **KEY3 短按** | 开始/停止 **TF 卡 WAV 录音**（保存至 `/sdcard/DSP_REC/REC_xxxx.wav`）；在合成器页开关琶音器 |
| **挥手靠近 AP3216C** | 非接触式一键静音开关（防啸叫保护） |
| **倾斜开发板 (QMA6100P)** | 左右倾斜扫频滤波器截止频率，前后倾斜调节合成器弯音 |

---

## 五、电脑端同步与实时示波器使用

1. 开发板上电后，电脑连接 Wi-Fi：
   - **SSID**: `ATK-DSP-Studio`
   - **密码**: `12345678`
2. 电脑浏览器打开 **`http://192.168.4.1`**，即可实时查看高帧率示波器、FFT、瀑布图、远程调参及下载 WAV 录音。
3. 使用 Python 命令行客户端自动同步数据到电脑：
   ```bash
   pip install websocket-client
   # 一键拉取 TF 卡中所有新 WAV 录音到电脑
   python pc_client/dsp_sync_studio.py sync-wav --out ./my_recordings
   # 采集 30 秒实时频谱与传感器遥测为 CSV
   python pc_client/dsp_sync_studio.py record-csv --seconds 30 --out ./telemetry.csv
   # 电脑端命令行远程修改 DSP 参数
   python pc_client/dsp_sync_studio.py remote --source 2 --fx 2 --cutoff 1800
   ```

---

## 六、运行本地 DSP 算法单元测试（无需开发板）

```bash
gcc -Wall -Wextra -Werror -O2 \
  -Icomponents/dsp_engine/include -Icomponents/ui_gfx/include \
  components/dsp_engine/src/dsp_engine.c components/ui_gfx/src/ui_gfx.c \
  tests/test_dsp_and_ui.c -lm -o test_dsp_and_ui && ./test_dsp_and_ui
```
