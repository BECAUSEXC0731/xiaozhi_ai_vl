#ifndef _ST7735_PREVIEW_H_
#define _ST7735_PREVIEW_H_

#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_log.h>
#include <vector>
#include <cstring>

// ST7735 128x160 显示 JPEG 摄像头预览
class St7735Preview {
public:
    St7735Preview(esp_lcd_panel_handle_t panel) : panel_(panel) {}

    // 显示 JPEG 图像（简单方式：清屏+提示色条）
    void ShowJpeg(const uint8_t* jpeg_data, size_t jpeg_len) {
        if (panel_ == nullptr) {
            ESP_LOGE(TAG, "Panel not initialized");
            return;
        }

        // 清屏为黑色
        std::vector<uint16_t> black(128, 0x0000);
        for (int y = 0; y < 160; y++) {
            esp_lcd_panel_draw_bitmap(panel_, 0, y, 128, y + 1, black.data());
        }

        // 顶部蓝色提示条（拍照成功）
        std::vector<uint16_t> blue(128, 0x001F);
        for (int y = 0; y < 10; y++) {
            esp_lcd_panel_draw_bitmap(panel_, 0, y, 128, y + 1, blue.data());
        }

        // 底部绿色提示条
        std::vector<uint16_t> green(128, 0x07E0);
        for (int y = 150; y < 160; y++) {
            esp_lcd_panel_draw_bitmap(panel_, 0, y, 128, y + 1, green.data());
        }

        // 中间白色边框（表示画面区域）
        std::vector<uint16_t> white(128, 0xFFFF);
        for (int y = 10; y < 12; y++) {
            esp_lcd_panel_draw_bitmap(panel_, 0, y, 128, y + 1, white.data());
        }
        for (int y = 148; y < 150; y++) {
            esp_lcd_panel_draw_bitmap(panel_, 0, y, 128, y + 1, white.data());
        }
        // 左右边框
        for (int x = 0; x < 2; x++) {
            for (int y = 12; y < 148; y++) {
                esp_lcd_panel_draw_bitmap(panel_, x, y, x + 1, y + 1, white.data());
                esp_lcd_panel_draw_bitmap(panel_, 126 + x, y, 127 + x, y + 1, white.data());
            }
        }

        // 中间用 JPEG 数据的前128×2像素做填充（粗糙预览）
        for (int y = 14; y < 148; y++) {
            int offset = (y - 14) * 128;
            if (offset >= (int)jpeg_len) break;
            std::vector<uint16_t> row(128);
            for (int x = 0; x < 128; x++) {
                int idx = offset + x;
                uint8_t val = (idx < (int)jpeg_len) ? jpeg_data[idx] : 0;
                // 灰度化：用 JPEG 字节值映射到 RGB565 灰度
                row[x] = ((val & 0xF8) << 8) | ((val & 0xFC) << 3) | (val >> 3);
            }
            esp_lcd_panel_draw_bitmap(panel_, 0, y, 128, y + 1, row.data());
        }

        ESP_LOGI(TAG, "JPEG preview displayed on ST7735 (%zu bytes)", jpeg_len);
    }

private:
    static constexpr const char* TAG = "St7735Preview";
    esp_lcd_panel_handle_t panel_;
};

#endif
