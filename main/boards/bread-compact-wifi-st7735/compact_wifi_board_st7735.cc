#include "wifi_board.h"
#include "audio_codecs/no_audio_codec.h"
#include "display/ssd1306_display.h"
#include "st7735_preview.h"
#include "system_reset.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "iot/thing_manager.h"
#include "led/single_led.h"

#include <wifi_station.h>
#include <esp_log.h>
#include <driver/i2c_master.h>
#include <esp_lcd_panel_vendor.h>
#include <driver/spi_common.h>

#define TAG "CompactWifiBoardST7735"

// 全局导出给 application.cc 的拍照预览
esp_lcd_panel_handle_t g_camera_lcd_panel = nullptr;

LV_FONT_DECLARE(font_puhui_14_1);
LV_FONT_DECLARE(font_awesome_14_1);

class CompactWifiBoardST7735 : public WifiBoard {
private:
    i2c_master_bus_handle_t display_i2c_bus_;
    Button boot_button_;
    Button touch_button_;
    Button volume_up_button_;
    Button volume_down_button_;
    Ssd1306Display* oled_display_;       // OLED — 保持原小智UI功能

    // ========== OLED I2C 初始化（保持原面包板功能） ==========
    void InitializeDisplayI2c() {
        i2c_master_bus_config_t bus_config = {
            .i2c_port = (i2c_port_t)0,
            .sda_io_num = DISPLAY_SDA_PIN,
            .scl_io_num = DISPLAY_SCL_PIN,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .intr_priority = 0,
            .trans_queue_depth = 0,
            .flags = {
                .enable_internal_pullup = 1,
            },
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &display_i2c_bus_));
    }

    void InitializeOledDisplay() {
        oled_display_ = new Ssd1306Display(display_i2c_bus_, DISPLAY_WIDTH, DISPLAY_HEIGHT,
            DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, &font_puhui_14_1, &font_awesome_14_1);
    }

    // ========== ST7735 SPI 初始化（仅摄像头预览） ==========
    void InitializeCameraLcdSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = CAMERA_LCD_MOSI_PIN;
        buscfg.miso_io_num = GPIO_NUM_NC;
        buscfg.sclk_io_num = CAMERA_LCD_CLK_PIN;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = CAMERA_LCD_WIDTH * CAMERA_LCD_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeCameraLcd() {
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_handle_t panel = nullptr;

        ESP_LOGI(TAG, "Install ST7735 panel IO for camera preview");
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = CAMERA_LCD_CS_PIN;
        io_config.dc_gpio_num = CAMERA_LCD_DC_PIN;
        io_config.spi_mode = 0;
        io_config.pclk_hz = 40 * 1000 * 1000;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

        ESP_LOGI(TAG, "Install ST7735 LCD driver");
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = CAMERA_LCD_RST_PIN;
        panel_config.rgb_ele_order = CAMERA_LCD_RGB_ORDER;
        panel_config.bits_per_pixel = 16;
        ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));

        esp_lcd_panel_reset(panel);
        esp_lcd_panel_init(panel);
        esp_lcd_panel_invert_color(panel, CAMERA_LCD_INVERT_COLOR);
        esp_lcd_panel_swap_xy(panel, CAMERA_LCD_SWAP_XY);
        esp_lcd_panel_mirror(panel, CAMERA_LCD_MIRROR_X, CAMERA_LCD_MIRROR_Y);

        // ST7735 不需要 LVGL（纯像素推送，不参与UI）
        // 直接保存 panel 引用供摄像头预览使用
        camera_lcd_panel_ = panel;
        g_camera_lcd_panel = panel;   // 导出给 application.cc
        camera_lcd_panel_io_ = panel_io;

        // 清屏为黑色
        std::vector<uint16_t> buffer(CAMERA_LCD_WIDTH, 0x0000);
        for (int y = 0; y < CAMERA_LCD_HEIGHT; y++) {
            esp_lcd_panel_draw_bitmap(panel, 0, y, CAMERA_LCD_WIDTH, y + 1, buffer.data());
        }
        ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
        ESP_LOGI(TAG, "ST7735 camera LCD ready (no LVGL)");
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting && !WifiStation::GetInstance().IsConnected()) {
                ResetWifiConfiguration();
            }
            app.ToggleChatState();
        });

        touch_button_.OnClick([this]() {
            ESP_LOGI(TAG, "=== 拍照按钮触发 ===");
            Application::GetInstance().TakePhoto();
        });

        volume_up_button_.OnClick([this]() {
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() + 10;
            if (volume > 100) volume = 100;
            codec->SetOutputVolume(volume);
            oled_display_->ShowNotification("音量 " + std::to_string(volume));
        });

        volume_up_button_.OnLongPress([this]() {
            GetAudioCodec()->SetOutputVolume(100);
            oled_display_->ShowNotification("最大音量");
        });

        volume_down_button_.OnClick([this]() {
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() - 10;
            if (volume < 0) volume = 0;
            codec->SetOutputVolume(volume);
            oled_display_->ShowNotification("音量 " + std::to_string(volume));
        });

        volume_down_button_.OnLongPress([this]() {
            GetAudioCodec()->SetOutputVolume(0);
            oled_display_->ShowNotification("已静音");
        });
    }

    void InitializeIot() {
        auto& thing_manager = iot::ThingManager::GetInstance();
        thing_manager.AddThing(iot::CreateThing("Speaker"));
        thing_manager.AddThing(iot::CreateThing("Lamp"));
    }

public:
    CompactWifiBoardST7735() :
        boot_button_(BOOT_BUTTON_GPIO),
        touch_button_(TOUCH_BUTTON_GPIO),
        volume_up_button_(VOLUME_UP_BUTTON_GPIO),
        volume_down_button_(VOLUME_DOWN_BUTTON_GPIO) {
        // OLED I2C
        InitializeDisplayI2c();
        InitializeOledDisplay();
        // ST7735 SPI
        InitializeCameraLcdSpi();
        InitializeCameraLcd();
        // 按键
        InitializeButtons();
        InitializeIot();
    }

    virtual Led* GetLed() override {
        static SingleLed led(BUILTIN_LED_GPIO);
        return &led;
    }

    virtual AudioCodec* GetAudioCodec() override {
#ifdef AUDIO_I2S_METHOD_SIMPLEX
        static NoAudioCodecSimplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT,
            AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
#else
        static NoAudioCodecDuplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_GPIO_BCLK, AUDIO_I2S_GPIO_WS, AUDIO_I2S_GPIO_DOUT, AUDIO_I2S_GPIO_DIN);
#endif
        return &audio_codec;
    }

    // 返回 OLED 作为主显示屏（保持小智原有UI）
    virtual Display* GetDisplay() override {
        return oled_display_;
    }

    // 摄像头 LCD 面板（给 camera.cc 推送像素用）
    esp_lcd_panel_handle_t camera_lcd_panel_ = nullptr;
    esp_lcd_panel_io_handle_t camera_lcd_panel_io_ = nullptr;
};

DECLARE_BOARD(CompactWifiBoardST7735);
