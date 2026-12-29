#!/usr/bin/env python3
"""
Generate a 14-slide 16:9 dark-instrument defense presentation (.pptx)
for a 4-person team presenting Project 1: ALIENTEK DNESP32S3 Real-Time Audio DSP Workstation & Wireless Oscilloscope.
"""

import os
from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE

C_BG      = RGBColor(0x08, 0x0C, 0x12)
C_CARD    = RGBColor(0x10, 0x18, 0x24)
C_CARD2   = RGBColor(0x16, 0x22, 0x33)
C_BORDER  = RGBColor(0x28, 0x40, 0x5C)
C_CYAN    = RGBColor(0x00, 0xE0, 0xFF)
C_GREEN   = RGBColor(0x00, 0xFF, 0x88)
C_AMBER   = RGBColor(0xFF, 0xC4, 0x00)
C_MAG     = RGBColor(0xDC, 0x50, 0xFF)
C_RED     = RGBColor(0xFF, 0x40, 0x58)
C_TEXT    = RGBColor(0xE8, 0xF1, 0xFA)
C_MUTED   = RGBColor(0x88, 0xA0, 0xBC)
C_WHITE   = RGBColor(0xFF, 0xFF, 0xFF)

FONT_CN = "Microsoft YaHei"


def set_bg(slide, color=C_BG):
    fill = slide.background.fill
    fill.solid()
    fill.fore_color.rgb = color


def add_box(slide, left, top, w, h, fill_rgb=C_CARD, border_rgb=C_BORDER, radius=True):
    st = MSO_SHAPE.ROUNDED_RECTANGLE if radius else MSO_SHAPE.RECTANGLE
    shp = slide.shapes.add_shape(st, Inches(left), Inches(top), Inches(w), Inches(h))
    shp.fill.solid()
    shp.fill.fore_color.rgb = fill_rgb
    if border_rgb:
        shp.line.color.rgb = border_rgb
        shp.line.width = Pt(1.2)
    else:
        shp.line.fill.background()
    if radius:
        try:
            shp.adjustments[0] = 0.06
        except Exception:
            pass
    return shp


def add_text(slide, left, top, w, h, text, size=18, color=C_TEXT, bold=False, align=PP_ALIGN.LEFT):
    tb = slide.shapes.add_textbox(Inches(left), Inches(top), Inches(w), Inches(h))
    tf = tb.text_frame
    tf.word_wrap = True
    p = tf.paragraphs[0]
    p.alignment = align
    r = p.add_run()
    r.text = text
    r.font.name = FONT_CN
    r.font.size = Pt(size)
    r.font.bold = bold
    r.font.color.rgb = color
    return tb


def add_bullets(slide, left, top, w, h, items, size=15, color=C_TEXT, space_after=8):
    tb = slide.shapes.add_textbox(Inches(left), Inches(top), Inches(w), Inches(h))
    tf = tb.text_frame
    tf.word_wrap = True
    for i, item in enumerate(items):
        p = tf.paragraphs[0] if i == 0 else tf.add_paragraph()
        p.space_after = Pt(space_after)
        if isinstance(item, tuple):
            lead, body = item
            r1 = p.add_run()
            r1.text = "▪ " + lead + "："
            r1.font.name = FONT_CN; r1.font.size = Pt(size); r1.font.bold = True; r1.font.color.rgb = C_CYAN
            r2 = p.add_run()
            r2.text = body
            r2.font.name = FONT_CN; r2.font.size = Pt(size); r2.font.color.rgb = color
        else:
            r = p.add_run()
            r.text = "▪ " + item
            r.font.name = FONT_CN; r.font.size = Pt(size); r.font.color.rgb = color
    return tb


def add_header(slide, page_num, total, title, sub, speaker, scol):
    set_bg(slide)
    add_box(slide, 0, 0, 13.333, 0.08, fill_rgb=scol, border_rgb=None, radius=False)
    add_text(slide, 0.55, 0.24, 9.2, 0.55, title, size=26, color=C_WHITE, bold=True)
    add_text(slide, 0.55, 0.79, 9.2, 0.35, sub, size=13, color=C_MUTED)
    b = add_box(slide, 10.35, 0.30, 2.45, 0.46, fill_rgb=C_CARD2, border_rgb=scol)
    b.text_frame.vertical_anchor = MSO_ANCHOR.MIDDLE
    p = b.text_frame.paragraphs[0]; p.alignment = PP_ALIGN.CENTER
    r = p.add_run(); r.text = speaker; r.font.name = FONT_CN; r.font.size = Pt(13); r.font.bold = True; r.font.color.rgb = scol
    add_box(slide, 0.55, 1.22, 12.23, 0.02, fill_rgb=C_BORDER, border_rgb=None, radius=False)
    add_text(slide, 0.55, 7.05, 9.2, 0.3, "基于 ESP32-S3 的双核实时音频 DSP 工作站与无线示波器  |  4人答辩", size=10.5, color=C_MUTED)
    add_text(slide, 11.4, 7.05, 1.4, 0.3, f"{page_num:02d} / {total:02d}", size=10.5, color=C_CYAN, bold=True, align=PP_ALIGN.RIGHT)


def build(out_path: str) -> None:
    prs = Presentation()
    prs.slide_width = Inches(13.333)
    prs.slide_height = Inches(7.5)
    blank = prs.slide_layouts[6]
    TOTAL = 14

    # 1. Cover
    s = prs.slides.add_slide(blank)
    set_bg(s)
    add_box(s, 0, 0, 13.333, 0.14, fill_rgb=C_GREEN, border_rgb=None, radius=False)
    add_box(s, 0.7, 1.0, 3.1, 0.42, fill_rgb=C_CARD2, border_rgb=C_GREEN)
    add_text(s, 0.7, 1.05, 3.1, 0.35, "嵌入式信号处理综合项目答辩", size=13.5, color=C_GREEN, bold=True, align=PP_ALIGN.CENTER)
    add_text(s, 0.7, 1.75, 11.9, 0.9, "双核实时音频 DSP 工作站与无线示波器", size=42, color=C_WHITE, bold=True)
    add_text(s, 0.7, 2.70, 11.8, 0.6,
             "正点原子 ESP32-S3 (N16R8) · 全双工 I2S DMA · 512点 FFT & 瀑布图 · 实时效果器/合成器 · WebSocket 示波器",
             size=17.5, color=C_CYAN)

    roles = [
        ("成员一 · 系统架构", "应用场景与痛点\n双核硬实时调度架构", C_CYAN),
        ("成员二 · 硬件驱动", "ES8388全双工防啸叫\n12类外设总线并发", C_GREEN),
        ("成员三 · DSP算法", "512点FFT与伯德图\n440Hz高精度音高测频", C_AMBER),
        ("成员四 · 界面与同步", "5大仪器视图与大屏\nPC同步与单元测试验证", C_MAG),
    ]
    for i, (rt, rd, col) in enumerate(roles):
        x = 0.7 + i * 3.05
        add_box(s, x, 4.15, 2.82, 1.75, fill_rgb=C_CARD, border_rgb=col)
        add_text(s, x + 0.16, 4.32, 2.5, 0.4, rt, size=15, color=col, bold=True)
        add_text(s, x + 0.16, 4.82, 2.5, 0.9, rd, size=13, color=C_TEXT)
    add_text(s, 0.7, 6.45, 11.8, 0.4,
             "汇报小组：4人团队  |  硬件：正点原子 ATK-DNESP32S3 (16MB Flash / 8MB OPI PSRAM)  |  框架：ESP-IDF v5.3",
             size=12.5, color=C_MUTED)

    # 2. Team & Agenda
    s = prs.slides.add_slide(blank)
    add_header(s, 2, TOTAL, "汇报脉络与 4 人分工", "从嵌入式硬实时架构到高精度音频 DSP 算法与实机验证", "主讲：成员一", C_CYAN)
    parts = [
        ("01", "项目定位、核心痛点与双核实时架构", "成员一（约 2 分钟）", "便携声学测试与合成一体化定位，Core 1 音频核与 Core 0 交互核的零阻塞解耦设计。", C_CYAN),
        ("02", "正点原子硬件集成与 ES8388 防啸叫设计", "成员二（约 2 分钟）", "12 类板载外设驱动、I2C0/SPI2 共享仲裁、ES8388 全双工 I2S0 路由与防啸叫机制。", C_GREEN),
        ("03", "手写实时 DSP 算法与合成器引擎", "成员三（约 2.5 分钟）", "512点 Radix-2 FFT、RBJ 双二阶滤波与伯德图、首峰抛物线音高检测、PSRAM 混响与合成器。", C_AMBER),
        ("04", "仪器级 UI、WebSocket 大屏与实测验证", "成员四（约 2.5 分钟）", "240×240 5 大视图、680B 二进制 WebSocket 无线示波器、PC Python 同步与单元测试结果。", C_MAG),
    ]
    for i, (num, t, who, d, col) in enumerate(parts):
        y = 1.55 + i * 1.32
        add_box(s, 0.65, y, 0.95, 1.05, fill_rgb=C_CARD2, border_rgb=col)
        add_text(s, 0.65, y + 0.25, 0.95, 0.6, num, size=24, color=col, bold=True, align=PP_ALIGN.CENTER)
        add_box(s, 1.75, y, 10.95, 1.05, fill_rgb=C_CARD, border_rgb=C_BORDER)
        add_text(s, 1.98, y + 0.12, 6.2, 0.4, t, size=18, color=C_WHITE, bold=True)
        add_text(s, 8.6, y + 0.14, 3.8, 0.35, who, size=14, color=col, bold=True, align=PP_ALIGN.RIGHT)
        add_text(s, 1.98, y + 0.54, 10.4, 0.45, d, size=13.5, color=C_MUTED)

    # 3. Background
    s = prs.slides.add_slide(blank)
    add_header(s, 3, TOTAL, "项目背景与设计目标", "把实验室昂贵的音频分析仪、效果器与合成器浓缩进一块 ESP32-S3 开发板", "主讲：成员一", C_CYAN)
    goals = [
        ("一机多用", "集「手持示波器 + 32段频谱/瀑布图分析仪 + 实时变声效果器 + 16步合成器 + WAV录音机」于一体。", C_CYAN),
        ("超低延迟", "32 kHz / 16-bit 立体声全双工 DMA，单帧 256 采样仅 8.0 ms 延迟，满足实时演奏与声学测试。", C_GREEN),
        ("体感交互", "突破传统按键局限：融合加速度计倾斜扫频、接近传感器挥手静音与电位器模拟旋钮控制。", C_AMBER),
        ("无线协同", "无需外接采集卡，板载 WebSocket 以 25+ FPS 向电脑浏览器推流，支持远程调参与 WAV 同步。", C_MAG),
    ]
    for i, (gt, gd, col) in enumerate(goals):
        x = 0.65 + (i % 2) * 6.15
        y = 1.55 + (i // 2) * 2.55
        add_box(s, x, y, 5.85, 2.25, fill_rgb=C_CARD, border_rgb=col)
        add_text(s, x + 0.25, y + 0.22, 5.3, 0.45, gt, size=20, color=col, bold=True)
        add_text(s, x + 0.25, y + 0.80, 5.35, 1.25, gd, size=14.5, color=C_TEXT)

    # 4. Dual-core architecture
    s = prs.slides.add_slide(blank)
    add_header(s, 4, TOTAL, "双核异构硬实时 FreeRTOS 调度架构", "Core 1 独占实时音频硬截止期，Core 0 承接图形、网络与存储抖动", "主讲：成员一", C_CYAN)
    add_box(s, 0.65, 1.55, 5.85, 5.10, fill_rgb=C_CARD, border_rgb=C_GREEN)
    add_text(s, 0.88, 1.75, 5.4, 0.45, "Core 1 · 硬实时音频核（优先级 20）", size=18, color=C_GREEN, bold=True)
    add_bullets(s, 0.88, 2.35, 5.4, 4.1, [
        ("严格时间预算", "32 kHz / 256 采样块 = 8,000 us 硬实时截止期。"),
        ("热循环零分配", "所有 FFT 缓冲、旋转因子、PSRAM 延迟线在开机预分配，主循环零 malloc/free。"),
        ("流水线执行", "I2S0 RX DMA → DSP 音效链/合成器 → 512点 FFT & 测频 → I2S0 TX DMA。"),
        ("无锁异步输出", "通过 256KB PSRAM 环形缓冲非阻塞推送给录音任务，绝不被 SD 卡写延迟卡死。"),
    ], size=14, space_after=10)

    add_box(s, 6.80, 1.55, 5.85, 5.10, fill_rgb=C_CARD, border_rgb=C_CYAN)
    add_text(s, 7.03, 1.75, 5.4, 0.45, "Core 0 · 交互、显示与网络核（优先级 5~8）", size=18, color=C_CYAN, bold=True)
    add_bullets(s, 7.03, 2.35, 5.4, 4.1, [
        ("50Hz 传感器融合", "轮询 XL9555 四按键短长按、QMA6100P 俯仰/翻滚角、AP3216C 接近手势与 RV1 ADC。"),
        ("25+ FPS 双缓冲 UI", "PSRAM 渲染 240×240 RGB565 帧缓冲，通过内部 DMA 分块直推 ST7789 屏幕。"),
        ("异步 WebSocket 推流", "以 680 字节紧凑二进制帧广播波形、128 点频谱与遥测，同时接收电脑端 JSON 控参。"),
        ("低优 WAV 落盘任务", "后台按 8KB 块写入 TF 卡，停止时回写标准 RIFF/WAV 头长度。"),
    ], size=14, space_after=10)

    # 5. Hardware integration
    s = prs.slides.add_slide(blank)
    add_header(s, 5, TOTAL, "硬件驱动架构：全板载 12 类元件协同", "完全对照正点原子 DNESP32S3 官方原理图，兼容 ESP-IDF v5.0~v5.5", "主讲：成员二", C_GREEN)
    rows = [
        ("ES8388 + I2S0", "I2C0 0x10 + IO3/9/10/14/46", "32kHz 16-bit 全双工立体声编解码，驱动板载麦/喇叭/3.5mm耳机"),
        ("ST7789 1.3寸屏", "SPI2 40MHz (CS=21, DC=40)", "内部 DMA 分块传输，与 TF 卡共享 SPI2 总线并自动仲裁"),
        ("XL9555 扩展 IO", "I2C0 0x20 (SDA=41, SCL=42)", "维护输出影子寄存器，管理 KEY0~3、SPK_EN、BEEP、LCD 复位背光"),
        ("QMA6100P 传感器", "I2C0 0x12 (14位 ±8G)", "EMA 平滑解算 Pitch/Roll 倾角，直接映射滤波器截止频率与弯音"),
        ("AP3216C + RV1", "I2C0 0x1E + ADC1_CH7 (IO8)", "施密特滞回挥手防啸叫静音 + 4x 过采样电位器增益平滑调节"),
        ("MicroSD TF 卡", "SPI2 (CS=IO2, FAT32)", "256KB PSRAM 环缓冲异步录制 WAV，无卡时优雅降级不阻塞启动"),
    ]
    for i, (c1, c2, c3) in enumerate(rows):
        y = 1.48 + i * 0.88
        bgc = C_CARD if i % 2 == 0 else C_CARD2
        add_box(s, 0.65, y, 2.3, 0.76, fill_rgb=bgc, border_rgb=C_BORDER, radius=False)
        add_box(s, 2.98, y, 3.6, 0.76, fill_rgb=bgc, border_rgb=C_BORDER, radius=False)
        add_box(s, 6.61, y, 6.1, 0.76, fill_rgb=bgc, border_rgb=C_BORDER, radius=False)
        add_text(s, 0.75, y + 0.18, 2.1, 0.4, c1, size=14, color=C_GREEN, bold=True)
        add_text(s, 3.08, y + 0.18, 3.4, 0.4, c2, size=13, color=C_WHITE, bold=True)
        add_text(s, 6.72, y + 0.18, 5.9, 0.45, c3, size=13, color=C_TEXT)

    # 6. ES8388 Anti-howling & Routing
    s = prs.slides.add_slide(blank)
    add_header(s, 6, TOTAL, "关键硬件攻坚：ES8388 全双工与防啸叫机制", "解决麦克风与扬声器同板近距离放置导致的声学正反馈啸叫", "主讲：成员二", C_GREEN)
    cards = [
        ("1. 寄存器级阻断模拟直通", "在 ES8388 混音器寄存器 0x27/0x2A 写入 0x90（LD2LO=1, LI2LO=0），彻底切断 MIC 到喇叭的内部模拟直通通路，仅允许 DSP 处理后的数字 DAC 信号输出。", C_CYAN),
        ("2. 三模式智能声学路由", "• MIC-ANA 分析仪：仅开 ADC，关闭喇叭功放防啸叫\n• MIC-FX 实时变声：降喇叭音量并优先耳机孔监听\n• SYNTH 合成器：开机默认全功率响喇叭，零啸叫开箱即玩", C_GREEN),
        ("3. 硬件+软件双重保护", "• 软件层：信号链前置 Noise Gate 噪声门 + 末端平滑 tanh 软削波限幅器防爆音\n• 硬件层：手掌靠近 AP3216C 红外接近传感器瞬间触发安全静音！", C_AMBER),
    ]
    for i, (ct, cd, col) in enumerate(cards):
        x = 0.65 + i * 4.10
        add_box(s, x, 1.65, 3.85, 4.95, fill_rgb=C_CARD, border_rgb=col)
        add_text(s, x + 0.20, 1.85, 3.45, 0.55, ct, size=17, color=col, bold=True)
        add_text(s, x + 0.20, 2.55, 3.45, 3.80, cd, size=14.2, color=C_TEXT)

    # 7. Memory & Bus Engineering
    s = prs.slides.add_slide(blank)
    add_header(s, 7, TOTAL, "总线并发仲裁与 8MB Octal PSRAM 内存规划", "压榨 N16R8 硬件红利，保障实时音频零欠载（Zero XRUN）", "主讲：成员二", C_GREEN)
    add_box(s, 0.65, 1.55, 5.85, 5.05, fill_rgb=C_CARD, border_rgb=C_CYAN)
    add_text(s, 0.88, 1.75, 5.4, 0.45, "8MB Octal PSRAM 空间分配图", size=18, color=C_CYAN, bold=True)
    add_bullets(s, 0.88, 2.35, 5.4, 4.0, [
        ("128 KB 浮点延迟混响线", "32,000 个 float 采样，支持最长 1.0 秒高质量反馈回声/太空混响。"),
        ("115.2 KB LCD 双缓冲显存", "240×240 RGB565-BE 整帧离屏渲染，再经 11.5KB 内部 DMA 暂存块极速推送。"),
        ("20 KB 声谱瀑布图环形矩阵", "缓存 156 帧 × 128 频点历史能量，实现丝滑滚屏热力图。"),
        ("256 KB 异步 WAV 录音环缓冲", "容纳 ~2 秒立体声 PCM，完全吸收 TF 卡随机擦写抖动。"),
    ], size=13.8, space_after=10)

    add_box(s, 6.80, 1.55, 5.85, 5.05, fill_rgb=C_CARD, border_rgb=C_GREEN)
    add_text(s, 7.03, 1.75, 5.4, 0.45, "跨版本 ESP-IDF v5 兼容与总线安全", size=18, color=C_GREEN, bold=True)
    add_bullets(s, 7.03, 2.35, 5.4, 4.0, [
        ("自适应 I2C 驱动层", "编译期检测 ESP_IDF_VERSION，自动适配 v5.2+ 新 i2c_master 与 v5.0/5.1 旧接口，加互斥锁保护 4 颗芯片并发。"),
        ("SPI2 原子帧传输", "刷屏时通过 spi_device_acquire_bus 原子持锁，与 FATFS SD 卡读写无缝共存。"),
        ("云端 CI 自动验证", "GitHub Actions 使用官方 espressif/idf:release-v5.3 容器自动编译打包，确保零警告通过。"),
    ], size=13.8, space_after=10)

    # 8. DSP Pipeline & Biquad
    s = prs.slides.add_slide(blank)
    add_header(s, 8, TOTAL, "核心算法一：级联音频效果链与 RBJ 双二阶滤波", "纯 C 单精度浮点手写 DSP 引擎，兼顾低延迟与高音质", "主讲：成员三", C_AMBER)
    add_box(s, 0.65, 1.50, 12.05, 1.25, fill_rgb=C_CARD2, border_rgb=C_AMBER)
    add_text(s, 0.85, 1.62, 11.6, 0.35, "6 级实时音频处理流水线（每 256 采样块实时执行）", size=15.5, color=C_AMBER, bold=True)
    add_text(s, 0.85, 2.05, 11.6, 0.55,
             "输入 PCM / 合成器  →  ① 噪声门  →  ② 双二阶参数滤波  →  ③ 环形调制变声  →  ④ Bitcrusher  →  ⑤ PSRAM 反馈延迟  →  ⑥ tanh 软限幅",
             size=14.2, color=C_GREEN, bold=True)

    add_box(s, 0.65, 3.00, 5.85, 3.70, fill_rgb=C_CARD, border_rgb=C_CYAN)
    add_text(s, 0.88, 3.18, 5.4, 0.42, "Direct Form II Transposed 双二阶滤波器", size=16.5, color=C_CYAN, bold=True)
    add_bullets(s, 0.88, 3.70, 5.4, 2.8, [
        ("5 种滤波拓扑", "Bypass / LPF 低通 / HPF 高通 / BPF 带通 / Notch 陷波，基于 RBJ Cookbook 实时重算系数。"),
        ("实时伯德图曲线", "直接对复频域传递函数 |H(e^jω)| 求模转 dB，在 1.3 寸屏实时绘制幅频响应曲线！"),
        ("实测精度", "1 kHz LPF 通带 -0.01dB、截止点 -3.01dB、8kHz 阻带 -40.26dB；Notch 陷波 -96.94dB。"),
    ], size=13.5, space_after=8)

    add_box(s, 6.80, 3.00, 5.85, 3.70, fill_rgb=C_CARD, border_rgb=C_MAG)
    add_text(s, 7.03, 3.18, 5.4, 0.42, "6 套创意音效 + 5 波形 16 步合成器", size=16.5, color=C_MAG, bold=True)
    add_bullets(s, 7.03, 3.70, 5.4, 2.8, [
        ("6 套实时音效", "Clean 原声、Echo 回声、Robot 机器人环形调制、Bitcrusher 8-bit 像素音、电话带通、太空混响。"),
        ("多波形 & 2-OP FM 合成", "正弦、锯齿、方波、三角及 1:2.756 载波调制比 FM 金属铃音 + 指数衰减包络。"),
        ("体感演奏", "QMA6100P 左右倾斜指数扫频截止频率 (250Hz~7.5kHz)，前后倾斜实现实时弯音。"),
    ], size=13.5, space_after=8)

    # 9. FFT + Trigger Scope + Pitch
    s = prs.slides.add_slide(blank)
    add_header(s, 9, TOTAL, "核心算法二：512点 FFT、触发示波器与高精度测频", "手写频域与时域双引擎，实测 440 Hz 纯音测频误差 0.0 Hz", "主讲：成员三", C_AMBER)
    boxes = [
        ("512点 Radix-2 原地 FFT",
         [("预计算加速", "开机预存 512 点 Hann 汉宁窗与 256 组旋转因子，消除频谱泄漏与热循环三角函数开销。"),
          ("32段对数谱 + 重力峰保", "将 62Hz~15kHz 映射为符合人耳听觉的对数 32 频段，加入快攻慢放与重力加速度下落峰值条。"),
          ("伪彩色瀑布图", "预建 256 级 Plasma 热力色表，156 帧历史滚动渲染声谱随时间演化。")],
         C_CYAN),
        ("滞回触发示波器 + 抛物线测频",
         [("滞回上升沿过零触发", "先武装于 -0.015 阈值之下，再捕获上升沿过零点，彻底消除示波器波形左右乱飘。"),
          ("首峰归一化自相关", "放弃易产生倍频误差的全局最大值，采用“跌落后首个显著峰值”策略根除低八度误判！"),
          ("三点抛物线亚采样插值", "在峰值邻域拟合二次曲线求极值，440Hz 纯音实测 440.0 Hz (A4)，精度达调音表级。")],
         C_GREEN),
    ]
    for i, (bt, bl, col) in enumerate(boxes):
        x = 0.65 + i * 6.15
        add_box(s, x, 1.55, 5.85, 5.10, fill_rgb=C_CARD, border_rgb=col)
        add_text(s, x + 0.22, 1.75, 5.4, 0.45, bt, size=18, color=col, bold=True)
        add_bullets(s, x + 0.22, 2.35, 5.4, 4.1, bl, size=14, space_after=12)

    # 10. Unit tests
    s = prs.slides.add_slide(blank)
    add_header(s, 10, TOTAL, "可移植算法核心与主机端数学单元测试", "将纯 C DSP 内核与硬件解耦，实现 -Wall -Wextra -Werror 零警告自动化测试", "主讲：成员三", C_AMBER)
    add_box(s, 0.65, 1.55, 12.05, 3.15, fill_rgb=C_CARD2, border_rgb=C_GREEN)
    add_text(s, 0.88, 1.72, 11.6, 0.38, "Linux 原生 GCC 单元测试实测输出（tests/test_dsp_and_ui.c）", size=16, color=C_GREEN, bold=True)
    log_txt = (
        "[TEST] 440Hz Tone  -> Pitch=440.0 Hz, Note=A4, RMS=-5.7 dBFS, Trig=1   (误差 0.0 Hz!)\n"
        "[TEST] FFT Peak    -> compressed bin=3 (理论 3.5), val=216             (主频精准命中)\n"
        "[TEST] LPF 1kHz    -> 200Hz=-0.01dB, 1kHz=-3.01dB, 8kHz=-40.26dB       (完美巴特沃斯 -3dB)\n"
        "[TEST] Notch 1kHz  -> 1kHz=-96.94dB                                    (深度陷波抑制)\n"
        "[TEST] Synth+FX[0..5] -> 全 6 套音效无 NaN/Inf/爆音，5 套 240×240 视图渲染零越界\n"
        "[TEST] PC Python Wire Protocol -> _Static_assert(sizeof(pkt) == 680) 字节严格对齐!"
    )
    add_text(s, 0.88, 2.22, 11.6, 2.35, log_txt, size=13.2, color=C_TEXT)

    add_box(s, 0.65, 4.98, 12.05, 1.70, fill_rgb=C_CARD, border_rgb=C_CYAN)
    add_text(s, 0.88, 5.14, 11.5, 0.38, "为什么这套工程实践在答辩中很加分？", size=16, color=C_CYAN, bold=True)
    add_text(s, 0.88, 5.58, 11.5, 0.95,
             "传统单片机代码把算法和硬件死绑在一起，调试全靠猜；我们采用「纯 C 算法内核 + HAL 硬件解耦 + 主机端数学回归测试 + GitHub Actions 官方容器 CI 编译」，真正做到工业级嵌入式软件开发规范。",
             size=14, color=C_TEXT)

    # 11. LCD 5 views
    s = prs.slides.add_slide(blank)
    add_header(s, 11, TOTAL, "1.3 寸屏 5 大仪器级视图与盲操交互", "自研轻量化图形引擎 + 5×7 点阵字库，零外部依赖流畅运行", "主讲：成员四", C_MAG)
    views = [
        ("视图 1：示波器 + 32段频谱", "上屏荧光绿触发示波器与主频音名，下屏 32 段彩色对数频谱与水平 VU 电平条。", C_GREEN),
        ("视图 2：声谱瀑布图", "240×156 实时滚屏 Plasma 伪彩色声谱热力图，直观展示和弦与扫频轨迹。", C_CYAN),
        ("视图 3：伯德图 + 传感器负载", "实时渲染滤波器幅频响应曲线、IMU 倾角、接近值、RV1 进度条与 Core 1 微秒负载。", C_AMBER),
        ("视图 4：16步合成器音序器", "大字音符（如 A#3）、16 格跑马灯音序面板与实时波形预览，现场视觉极吸睛！", C_MAG),
        ("视图 5：Wi-Fi & TF 卡同步页", "展示热点 SSID/IP、WebSocket 在线客户端数、SD 剩余容量与录音计时器。", C_RED),
    ]
    for i, (vt, vd, col) in enumerate(views):
        x = 0.55 + (i % 3) * 4.15 if i < 3 else 2.60 + (i - 3) * 4.15
        y = 1.50 if i < 3 else 4.20
        add_box(s, x, y, 3.92, 2.40, fill_rgb=C_CARD, border_rgb=col)
        add_text(s, x + 0.18, y + 0.18, 3.55, 0.42, vt, size=16, color=col, bold=True)
        add_text(s, x + 0.18, y + 0.72, 3.55, 1.50, vd, size=13.5, color=C_TEXT)

    # 12. WebSocket PC Studio + Python
    s = prs.slides.add_slide(blank)
    add_header(s, 12, TOTAL, "电脑端双轨同步生态：WebSocket 示波器 + Python 套件", "680 字节紧凑二进制协议 · 25 FPS 仅占 17 KB/s 带宽 · 双向实时控参", "主讲：成员四", C_MAG)
    add_box(s, 0.65, 1.55, 5.85, 5.10, fill_rgb=C_CARD, border_rgb=C_CYAN)
    add_text(s, 0.88, 1.75, 5.4, 0.45, "板载 HTML5 无线示波器（零安装）", size=17.5, color=C_CYAN, bold=True)
    add_bullets(s, 0.88, 2.32, 5.4, 4.1, [
        ("直连即用", "电脑连 Wi-Fi「ATK-DSP-Studio」打开 http://192.168.4.1，网页直接嵌入 Flash，无需外网。"),
        ("60fps Canvas 渲染", "同步呈现高分辨率触发示波器、128 频点频谱柱与滚动彩色瀑布图。"),
        ("双向实时滑块调参", "电脑端拖动截止频率、Q值、延迟反馈、BPM 与一键切换开发板 LCD 画面。"),
        ("TF 卡 WAV 一键下载", "直接列出 /sdcard/DSP_REC/*.wav 录音并下载到电脑回放。"),
    ], size=13.8, space_after=10)

    add_box(s, 6.80, 1.55, 5.85, 5.10, fill_rgb=C_CARD, border_rgb=C_MAG)
    add_text(s, 7.03, 1.75, 5.4, 0.45, "PC Python 自动化同步脚本 & 实机演示剧本", size=17.5, color=C_MAG, bold=True)
    add_bullets(s, 7.03, 2.32, 5.4, 4.1, [
        ("dsp_sync_studio.py", "支持 sync-wav 批量拉取录音、record-csv 录制频谱与传感器遥测供 MATLAB 分析。"),
        ("演示 1：开机即响合成器", "板子上电播放 16 步音序旋律，左右倾斜开发板听音色扫频变化！"),
        ("演示 2：切换 5 大视图与音效", "按 KEY0 展示示波器/瀑布图/伯德图，按 KEY2 切换机器人/8-bit/太空混响。"),
        ("演示 3：电脑大屏联动", "投影打开 192.168.4.1，拖动电脑滑块实时控制手里开发板的音色与屏幕！"),
    ], size=13.8, space_after=10)

    # 13. Summary KPIs
    s = prs.slides.add_slide(blank)
    add_header(s, 13, TOTAL, "实测性能汇总与工程价值", "已真机实拍一次点亮运行 · CI 编译与数学单元测试全绿通过", "主讲：成员四", C_MAG)
    kpis = [
        ("8.0 ms", "32kHz 全双工音频块周期\nCore 1 硬实时零丢帧", C_GREEN),
        ("0.0 Hz", "440Hz A4 纯音测频误差\n首峰自相关 + 抛物线插值", C_CYAN),
        ("680 B", "单帧 WebSocket 二进制遥测\n含 240 波形 + 128 FFT 频点", C_AMBER),
        ("12 类", "板载元件全驱动联动\n零外接模块实现整机工作站", C_MAG),
    ]
    for i, (kv, kd, col) in enumerate(kpis):
        x = 0.65 + i * 3.08
        add_box(s, x, 1.65, 2.86, 2.25, fill_rgb=C_CARD, border_rgb=col)
        add_text(s, x + 0.15, 1.90, 2.56, 0.65, kv, size=28, color=col, bold=True, align=PP_ALIGN.CENTER)
        add_text(s, x + 0.15, 2.70, 2.56, 1.0, kd, size=13, color=C_TEXT, align=PP_ALIGN.CENTER)

    add_box(s, 0.65, 4.25, 12.05, 2.45, fill_rgb=C_CARD2, border_rgb=C_BORDER)
    add_text(s, 0.90, 4.42, 11.5, 0.42, "后续扩展方向", size=17, color=C_GREEN, bold=True)
    add_bullets(s, 0.90, 4.92, 11.5, 1.65, [
        ("ESP-DSP SIMD 向量加速", "结合 ESP32-S3 Xtensa PIE 向量指令，将 FFT 升级至 2048 点并实现 10 段图形均衡器。"),
        ("USB Audio / MIDI 声卡", "利用板载右侧原生 USB-OTG 口实现免驱 USB 声卡与 MIDI 体感控制器功能。"),
    ], size=14)

    # 14. Thank you
    s = prs.slides.add_slide(blank)
    set_bg(s)
    add_box(s, 0, 0, 13.333, 0.14, fill_rgb=C_CYAN, border_rgb=None, radius=False)
    add_text(s, 1.0, 2.0, 11.333, 1.0, "感谢各位老师与评委聆听！", size=44, color=C_WHITE, bold=True, align=PP_ALIGN.CENTER)
    add_text(s, 1.0, 3.2, 11.333, 0.6, "欢迎现场体验实机效果与提问交流 (Q&A)", size=22, color=C_GREEN, align=PP_ALIGN.CENTER)
    add_box(s, 2.6, 4.35, 8.133, 1.45, fill_rgb=C_CARD, border_rgb=C_BORDER)
    add_text(s, 2.8, 4.55, 7.733, 1.1,
             "开源仓库：github.com/yuanshenpalyer/atk-esp32s3-dsp-studio\n"
             "现场示波器热点：ATK-DSP-Studio（密码：12345678）  |  访问地址：http://192.168.4.1",
             size=14.5, color=C_CYAN, align=PP_ALIGN.CENTER)

    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    prs.save(out_path)
    print(f"Successfully generated Project 1 14-slide PPTX: {out_path}")


if __name__ == "__main__":
    out = os.path.join(os.path.dirname(__file__), "..", "docs", "实时音频DSP工作站与无线示波器_4人答辩PPT.pptx")
    build(out)
