#include "display_manager.hpp"

#include <algorithm>
#include <cstring>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_ili9341.h"
#include "esp_log.h"

namespace sdb {

namespace {
constexpr const char* TAG = "display_manager";

// Verified conflict-free SPI pins for KMRTM28028-SPI
constexpr spi_host_device_t LCD_SPI_HOST = SPI2_HOST;
constexpr int PIN_MOSI = 42;
constexpr int PIN_SCLK = 41;
constexpr int PIN_CS   = 1;
constexpr int PIN_DC   = 2;
constexpr int PIN_RST  = 47;
constexpr int PIN_BL   = 21;

constexpr int LCD_PIXEL_CLOCK_HZ = 40 * 1000 * 1000;  // 40 MHz SPI
constexpr int DMA_CHUNK_LINES    = 20;                // 320 * 20 * 2 = 12.8 KB DMA buffer
}  // namespace

DisplayManager& DisplayManager::instance() {
    static DisplayManager inst;
    return inst;
}

esp_err_t DisplayManager::init() {
    // 1. Configure Backlight GPIO (start OFF until panel is initialized)
    gpio_config_t bl_cfg{};
    bl_cfg.pin_bit_mask = (1ULL << PIN_BL);
    bl_cfg.mode         = GPIO_MODE_OUTPUT;
    ESP_ERROR_CHECK(gpio_config(&bl_cfg));
    set_backlight(false);

    // 2. Allocate a small DMA-capable chunk buffer in Internal RAM
    const size_t buf_pixels = static_cast<size_t>(WIDTH) * DMA_CHUNK_LINES;
    dma_buf_ = static_cast<uint16_t*>(
        heap_caps_malloc(buf_pixels * sizeof(uint16_t), MALLOC_CAP_DMA));
    if (dma_buf_ == nullptr) {
        ESP_LOGE(TAG, "Failed to allocate SPI DMA buffer");
        return ESP_ERR_NO_MEM;
    }

    // 3. Initialize SPI2 bus with automatic GDMA
    spi_bus_config_t buscfg{};
    buscfg.mosi_io_num     = PIN_MOSI;
    buscfg.miso_io_num     = -1;
    buscfg.sclk_io_num     = PIN_SCLK;
    buscfg.quadwp_io_num   = -1;
    buscfg.quadhd_io_num   = -1;
    buscfg.max_transfer_sz = static_cast<int>(buf_pixels * sizeof(uint16_t)) + 8;
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO));

    // 4. Attach ILI9341 panel IO to SPI2
    esp_lcd_panel_io_spi_config_t io_cfg{};
    io_cfg.cs_gpio_num       = PIN_CS;
    io_cfg.dc_gpio_num       = PIN_DC;
    io_cfg.spi_mode          = 0;
    io_cfg.pclk_hz           = LCD_PIXEL_CLOCK_HZ;
    io_cfg.trans_queue_depth = 10;
    io_cfg.lcd_cmd_bits      = 8;
    io_cfg.lcd_param_bits    = 8;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(
        static_cast<esp_lcd_spi_bus_handle_t>(LCD_SPI_HOST), &io_cfg, &io_handle_));

    // 5. Create and initialize the ILI9341 panel driver
    esp_lcd_panel_dev_config_t panel_cfg{};
    panel_cfg.reset_gpio_num = PIN_RST;
    panel_cfg.rgb_ele_order  = LCD_RGB_ELEMENT_ORDER_BGR;
    panel_cfg.bits_per_pixel = 16;
    ESP_ERROR_CHECK(esp_lcd_new_panel_ili9341(io_handle_, &panel_cfg, &panel_handle_));

    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle_));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle_));

    // Set Landscape orientation (320x240)
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel_handle_, true));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel_handle_, false, false));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle_, true));

    fill_screen(rgb565(0, 0, 0));
    set_backlight(true);

    ESP_LOGI(TAG, "ILI9341 2.8\" TFT initialized (%ux%u @ %d MHz)",
             WIDTH, HEIGHT, LCD_PIXEL_CLOCK_HZ / 1000000);
    return ESP_OK;
}

void DisplayManager::set_backlight(bool on) {
    gpio_set_level(static_cast<gpio_num_t>(PIN_BL), on ? 1 : 0);
}

esp_err_t DisplayManager::fill_rect(int x, int y, int w, int h, uint16_t color) {
    if (panel_handle_ == nullptr || dma_buf_ == nullptr || w <= 0 || h <= 0) {
        return ESP_ERR_INVALID_STATE;
    }

    const int x_end = std::min(x + w, static_cast<int>(WIDTH));
    const int y_end = std::min(y + h, static_cast<int>(HEIGHT));
    const int clip_w = x_end - x;
    if (clip_w <= 0 || y >= y_end) {
        return ESP_OK;
    }

    const int max_lines = std::max(1, (static_cast<int>(WIDTH) * DMA_CHUNK_LINES) / clip_w);
    const int fill_count = clip_w * std::min(max_lines, y_end - y);
    for (int i = 0; i < fill_count; ++i) {
        dma_buf_[i] = color;
    }

    for (int cur_y = y; cur_y < y_end; cur_y += max_lines) {
        const int chunk_h = std::min(max_lines, y_end - cur_y);
        esp_err_t err = esp_lcd_panel_draw_bitmap(
            panel_handle_, x, cur_y, x_end, cur_y + chunk_h, dma_buf_);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

esp_err_t DisplayManager::fill_screen(uint16_t color) {
    return fill_rect(0, 0, WIDTH, HEIGHT, color);
}

esp_err_t DisplayManager::draw_bitmap(int x, int y, int w, int h, const uint16_t* pixels) {
    if (panel_handle_ == nullptr || dma_buf_ == nullptr || pixels == nullptr || w <= 0 || h <= 0) {
        return ESP_ERR_INVALID_STATE;
    }

    const int max_lines = std::max(1, (static_cast<int>(WIDTH) * DMA_CHUNK_LINES) / w);
    for (int row = 0; row < h; row += max_lines) {
        const int chunk_h = std::min(max_lines, h - row);
        const size_t chunk_bytes = static_cast<size_t>(w) * chunk_h * sizeof(uint16_t);
        std::memcpy(dma_buf_, pixels + (row * w), chunk_bytes);

        esp_err_t err = esp_lcd_panel_draw_bitmap(
            panel_handle_, x, y + row, x + w, y + row + chunk_h, dma_buf_);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

}  // namespace sdb