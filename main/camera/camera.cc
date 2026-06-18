#include "camera.h"
#include <esp_log.h>

#define TAG "Camera"

// ==================== 摄像头引脚定义（无冲突版） ====================
// 面包板 bread-compact-wifi 已占用: 0,4,5,6,7,15,16,39,40,41,42,47,48
// 以下引脚均空闲可用

#define CAM_PIN_PWDN    -1       // 不接
#define CAM_PIN_RESET   21       // 摄像头复位
#define CAM_PIN_XCLK    -1       // 不接（OV2640使用内部晶振）
#define CAM_PIN_SIOD    38       // SCCB数据
#define CAM_PIN_SIOC    9        // SCCB时钟

#define CAM_PIN_D0      10       // Y2
#define CAM_PIN_D1      11       // Y3
#define CAM_PIN_D2      12       // Y4
#define CAM_PIN_D3      13       // Y5
#define CAM_PIN_D4      14       // Y6
#define CAM_PIN_D5      17       // Y7
#define CAM_PIN_D6      18       // Y8
#define CAM_PIN_D7      8        // Y9

#define CAM_PIN_VSYNC   3        // 垂直同步
#define CAM_PIN_HREF    2        // 水平参考
#define CAM_PIN_PCLK    1        // 像素时钟

Camera::Camera() {
}

Camera::~Camera() {
    if (initialized_) {
        esp_camera_deinit();
        initialized_ = false;
    }
}

bool Camera::Initialize() {
    ESP_LOGI(TAG, "Initializing camera...");

    camera_config_t config = {};
    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer = LEDC_TIMER_0;
    config.pin_d0 = CAM_PIN_D0;
    config.pin_d1 = CAM_PIN_D1;
    config.pin_d2 = CAM_PIN_D2;
    config.pin_d3 = CAM_PIN_D3;
    config.pin_d4 = CAM_PIN_D4;
    config.pin_d5 = CAM_PIN_D5;
    config.pin_d6 = CAM_PIN_D6;
    config.pin_d7 = CAM_PIN_D7;
    config.pin_xclk = CAM_PIN_XCLK;
    config.pin_pclk = CAM_PIN_PCLK;
    config.pin_vsync = CAM_PIN_VSYNC;
    config.pin_href = CAM_PIN_HREF;
    config.pin_sccb_sda = CAM_PIN_SIOD;
    config.pin_sccb_scl = CAM_PIN_SIOC;
    config.pin_pwdn = CAM_PIN_PWDN;
    config.pin_reset = CAM_PIN_RESET;

    // XCLK = 模组自带晶振频率
    // 大多数 OV2640 模组使用 24MHz 晶振
    config.xclk_freq_hz = 24000000;

    // 图像参数
    config.pixel_format = PIXFORMAT_JPEG;
    config.frame_size = FRAMESIZE_QVGA;   // 320x240
    config.jpeg_quality = 8;              // 0-63, 越小质量越高
    config.fb_count = 1;
    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

    // 初始化摄像头
    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Camera init failed: 0x%x", err);
        return false;
    }

    // 配置 OV2640 传感器参数
    sensor_t* s = esp_camera_sensor_get();
    if (s != nullptr) {
        s->set_framesize(s, FRAMESIZE_QVGA);
        s->set_quality(s, 12);
        s->set_exposure_ctrl(s, 1);
        s->set_aec2(s, 0);
        s->set_ae_level(s, 0);
        s->set_aec_value(s, 450);
        s->set_gain_ctrl(s, 1);
        s->set_agc_gain(s, 0);
        s->set_gainceiling(s, (gainceiling_t)2);
        s->set_whitebal(s, 1);
        s->set_awb_gain(s, 1);
        s->set_wb_mode(s, 0);
        s->set_brightness(s, 1);
        s->set_contrast(s, 1);
        s->set_saturation(s, 1);
        s->set_bpc(s, 0);
        s->set_wpc(s, 1);
        s->set_raw_gma(s, 1);
        s->set_lenc(s, 1);
        s->set_dcw(s, 1);
        s->set_hmirror(s, 0);
        s->set_vflip(s, 0);
        s->set_special_effect(s, 0);
        s->set_colorbar(s, 0);
    }

    initialized_ = true;
    ESP_LOGI(TAG, "Camera initialized successfully");
    return true;
}

bool Camera::Capture(std::vector<uint8_t>& jpeg_data) {
    if (!initialized_) {
        ESP_LOGE(TAG, "Camera not initialized");
        return false;
    }

    // 丢弃旧缓冲区
    if (fb_ != nullptr) {
        esp_camera_fb_return(fb_);
        fb_ = nullptr;
    }

    // 直接捕获一帧
    fb_ = esp_camera_fb_get();
    if (fb_ == nullptr) {
        ESP_LOGE(TAG, "Camera capture failed");
        return false;
    }

    if (fb_->format != PIXFORMAT_JPEG) {
        ESP_LOGE(TAG, "Unexpected pixel format: %d", fb_->format);
        esp_camera_fb_return(fb_);
        fb_ = nullptr;
        return false;
    }

    jpeg_data.assign(fb_->buf, fb_->buf + fb_->len);
    ESP_LOGI(TAG, "Captured JPEG: %zu bytes (%dx%d)",
             fb_->len, fb_->width, fb_->height);

    esp_camera_fb_return(fb_);
    fb_ = nullptr;
    return true;
}
