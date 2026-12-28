#pragma once

#include <cstdint>
#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"

namespace sdb {

class DisplayManager {
public:
    static constexpr uint16_t WIDTH  = 320;
    static constexpr uint16_t HEIGHT = 240;

    // Helper: converts 8-bit R,G,B to byte-swapped RGB565 for SPI ILI9341
    static constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
        const uint16_t c = static_cast<uint16_t>(
            ((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
        return static_cast<uint16_t>((c << 8) | (c >> 8));
    }

    static DisplayManager& instance();

    esp_err_t init();
    void set_backlight(bool on);
    esp_err_t fill_rect(int x, int y, int w, int h, uint16_t color);
    esp_err_t fill_screen(uint16_t color);
    esp_err_t draw_bitmap(int x, int y, int w, int h, const uint16_t* pixels);

private:
    DisplayManager() = default;

    esp_lcd_panel_io_handle_t io_handle_ = nullptr;
    esp_lcd_panel_handle_t panel_handle_ = nullptr;
    uint16_t* dma_buf_                   = nullptr;
};

}  // namespace sdb