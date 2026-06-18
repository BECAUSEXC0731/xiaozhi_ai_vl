# 摄像头视觉功能配置指南（面包板 ESP32-S3 + ST7735 + OV2640）

## 概述

本功能为小智 AI 聊天机器人扩展了完整的视觉对话能力：

1. **OV2640 摄像头** → 拍照采集 JPEG 图像
2. **ST7735 LCD (128×160)** → 实时显示摄像头采集画面
3. **vLLM VL 模型** → HTTP POST 发送图片，获取 AI 视觉描述
4. **OLED (I2C, 保持原功能)** → 显示小智原有 UI（状态、表情、对话）
5. **MQTT → LLM → TTS** → VL 描述文字发送给语言模型，生成自然语音回复

---

## 硬件连接

### 完整引脚接线表

```
═══ ST7735 LCD (128×160, SPI, 摄像头预览) ═══
MOSI (SDA)  → GPIO 45
CLK  (SCK)  → GPIO 20
DC   (A0)   → GPIO 46
CS          → GPIO 19
RST         → 不接（软件复位）
BL   (背光)  → 3.3V（常亮）
VCC         → 3.3V
GND         → GND

═══ OLED (I2C, 保持小智原有 UI) ═══
SDA  → GPIO 41
SCL  → GPIO 42
VCC  → 3.3V
GND  → GND

═══ OV2640 摄像头 (DVP 并行接口) ═══
D0 (Y2)   → GPIO 10    数据位 0
D1 (Y3)   → GPIO 11    数据位 1
D2 (Y4)   → GPIO 12    数据位 2
D3 (Y5)   → GPIO 13    数据位 3
D4 (Y6)   → GPIO 14    数据位 4
D5 (Y7)   → GPIO 17    数据位 5
D6 (Y8)   → GPIO 18    数据位 6
D7 (Y9)   → GPIO 8     数据位 7
PCLK      → GPIO 1     像素时钟
VSYNC     → GPIO 3     垂直同步
HREF      → GPIO 2     水平参考
SIOD      → GPIO 38    SCCB 数据
SIOC      → GPIO 9     SCCB 时钟
RESET     → GPIO 21    摄像头复位
PWDN      → 不接       掉电控制
XCLK      → 不接       模组自带 24MHz 晶振

═══ 音频 I2S (保持不变) ═══
MIC  WS   → GPIO 4
MIC  SCK  → GPIO 5
MIC  DIN  → GPIO 6
SPK  DOUT → GPIO 7
SPK  BCLK → GPIO 15
SPK  LRCK → GPIO 16

═══ 按键 (保持不变) ═══
BOOT        → GPIO 0   单击：切换对话
拍照        → GPIO 47  单击：拍照 + AI 视觉分析
音量+       → GPIO 40
音量-       → GPIO 39
LED         → GPIO 48
```

### 引脚占用总览

```
GPIO:  0  1  2  3  4  5  6  7  8  9 10 11 12 13 14 15 16
       B  C  C  C  A  A  A  A  C  C  C  C  C  C  C  A  A

GPIO: 17 18 19 20 21 22..29 30..32 33..37 38 39 40 41 42
       C  C  L  L  C   ----  FLASH  PSRAM  C  B  B  O  O

GPIO: 43 44 45 46 47 48
       U  U  L  L  B  B

A=音频  B=按键/LED  C=摄像头  L=ST7735 LCD  O=OLED  U=UART(禁止)

✅ 全部无冲突！
```

---

## 软件配置

### 1. 选择板型并启用功能

```bash
idf.py menuconfig
```

```
Xiaozhi Assistant →
  Board Type → 面包板新版接线（WiFi）+ ST7735 + 摄像头
  OLED Type → SSD1306, 分辨率128x64

  [*] 启用摄像头视觉功能
  视觉 API 地址:  http://你的IP:8000/v1/chat/completions
  视觉模型名称:  my-local-model  (你的 vLLM 模型名)
  VL 系统提示词:  你是一个AI视觉助手，请用简洁的中文描述图片内容
  LLM 上下文提示词: 我刚才拍了一张照片，AI识别到：{vl_result}...
```

### 2. 清理并重新配置（如果选项不出现）

```bash
rm -f sdkconfig sdkconfig.old
rm -rf build
idf.py set-target esp32s3
idf.py menuconfig
```

### 3. 编译和烧录

```bash
idf.py build
idf.py -p COM3 flash monitor
```

---

## 按键操作

| 按键 | 操作 | 功能 |
|------|------|------|
| **BOOT** (GPIO 0) | 单击 | 切换对话状态 / 配网 |
| **拍照** (GPIO 47) | **单击** | 📷 **拍照 + AI 视觉分析 + TTS 语音播报** |
| 音量+ (GPIO 40) | 单击/长按 | 音量控制 |
| 音量- (GPIO 39) | 单击/长按 | 音量控制 |

---

## 工作流程

```
按 GPIO 47 拍照 →
  ├─ ST7735 LCD 显示摄像头预览画面
  ├─ HTTP POST JPEG → vLLM VL 模型 → 获取图像描述
  ├─ OLED 显示 "✅ 拍照完成" + VL 描述文字
  └─ MQTT SendText → 小智服务器 LLM → TTS 语音播放
       "你好！我看到你拍了一张照片，画面里..."
```

---

## 屏幕反馈

| 阶段 | OLED 状态行 | OLED 消息 | 表情 | ST7735 |
|------|-----------|---------|------|--------|
| 拍照触发 | 📷 拍照中... | — | 😐 | — |
| 捕获成功 | 📷 分析中... | AI 视觉分析中... | 😐 | 摄像头画面 |
| VL 成功 | ✅ 拍照完成 | VL 返回的描述文字 | 😊 | 摄像头画面 |
| VL 失败 | 识别失败 | 错误原因 | 😔 | — |
| 摄像头错误 | 摄像头错误 | 初始化失败，请检查接线 | 😔 | — |

---

## 串口日志示例

```
I (18324) CompactWifiBoardST7735: === 拍照按钮触发 ===
I (18324) Application: ========== 📷 TakePhoto() 开始 ==========
I (18394) Camera: Initializing camera...
I (18434) camera: Detected OV2640 camera
I (18634) Camera: Camera initialized successfully
I (11329) Camera: Captured JPEG: 6301 bytes (320x240)
I (11349) Application: [拍照] 步骤3: HTTP POST → vLLM
I (12799) VisionProtocol: Vision result: 这是一张手指的特写照片...
I (12839) Application: [拍照] VL描述: 这是一张手指的特写照片...
  → OLED 显示结果
  → MQTT 发送给 LLM → TTS 语音播放
```

---

## 服务端配置 (vLLM)

```bash
python -m vllm.entrypoints.openai.api_server \
    --model /path/to/your/vl-model \
    --host 0.0.0.0 \
    --port 8000
```

### WSL2 用户特别注意

如果 vLLM 运行在 WSL2 中，需要设置端口转发：

```powershell
# Windows PowerShell (管理员)
# 1. 查看 WSL2 IP
wsl -- ip addr show eth0

# 2. 设置端口转发（假设 WSL2 IP 为 172.24.183.0）
netsh interface portproxy add v4tov4 listenport=8000 listenaddress=0.0.0.0 connectport=8000 connectaddress=172.24.183.0

# 3. 开放防火墙
netsh advfirewall firewall add rule name="WSL2 vLLM" dir=in action=allow protocol=tcp localport=8000

# 4. 验证（另一台电脑测试）
curl http://Windows主机IP:8000/v1/models
```

然后 ESP32 的 API URL 设为 `http://Windows主机IP:8000/v1/chat/completions`。

---

## 文件结构

```
main/
├── camera/
│   ├── camera.h                  # 摄像头驱动接口
│   └── camera.cc                 # OV2640 实现 (QVGA, quality=8)
├── protocols/
│   ├── vision_protocol.h         # VL HTTP 协议接口
│   └── vision_protocol.cc        # HTTP POST → vLLM (OpenAI 兼容)
├── boards/bread-compact-wifi-st7735/
│   ├── config.h                  # 双屏引脚定义 (OLED + ST7735)
│   ├── compact_wifi_board_st7735.cc  # 板级初始化
│   └── st7735_preview.h          # ST7735 JPEG 预览
├── application.h                 # TakePhoto() 声明
├── application.cc                # 拍照 → VL → LLM → TTS 流程
├── Kconfig.projbuild             # 视觉功能 Kconfig 选项
├── CMakeLists.txt                # 编译配置
└── idf_component.yml             # esp32-camera 依赖
```

---

## 故障排除

| 问题 | 可能原因 | 解决方案 |
|------|---------|---------|
| 拍照后 crash | pthread 内存不足 | 已修复：不重复 OpenAudioChannel |
| VL 描述模糊 | JPEG 质量太低 | quality=8（0-63，越小越好） |
| DMA 缓冲区失败 | 内部 RAM 不足 | SPIRAM_MALLOC_RESERVE_INTERNAL=16384 |
| ST7735 不显示 | 引脚冲突 PSRAM | 已避开 GPIO 33-37 |
| vLLM 无请求 | 网络不可达 | 检查 ESP32 能否 ping 通 vLLM IP |
| OTA 覆盖修改 | 自动升级 | CheckNewVersion 已禁用 |
| 使用 Websocket 协议 | 不打开音频通道 | 直接发送文本消息给 LLM |
| 图片发送给 VL 模型质量低 | jpeg_quality偏高/xclk频率错误 | quality=8, xclk=24MHz (OV2640晶振) |
