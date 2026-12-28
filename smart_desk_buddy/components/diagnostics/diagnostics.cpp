#include "diagnostics.hpp"

#include <cinttypes>
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

namespace sdb {

namespace {
constexpr const char* TAG = "diagnostics";
}  // namespace

void Diagnostics::log_hardware_info() {
    esp_chip_info_t chip_info{};
    esp_chip_info(&chip_info);

    uint32_t flash_size = 0;
    const esp_err_t flash_err = esp_flash_get_size(nullptr, &flash_size);

    ESP_LOGI(TAG, "==========================================");
    ESP_LOGI(TAG, "Smart Desk Buddy — System Diagnostics");
    ESP_LOGI(TAG, "Chip: %s (%d cores, rev v%d.%d)",
             CONFIG_IDF_TARGET,
             chip_info.cores,
             chip_info.revision / 100,
             chip_info.revision % 100);

    if (flash_err == ESP_OK) {
        ESP_LOGI(TAG, "Flash: %" PRIu32 " MB (%s)",
                 flash_size / (1024 * 1024),
                 (chip_info.features & CHIP_FEATURE_EMB_FLASH) ? "embedded" : "external");
    } else {
        ESP_LOGE(TAG, "Flash size read failed: %s", esp_err_to_name(flash_err));
    }
    ESP_LOGI(TAG, "==========================================");
}

void Diagnostics::log_memory_status() {
    const size_t int_free  = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    const size_t int_min   = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
    const size_t int_total = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);

    const size_t psram_free  = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    const size_t psram_min   = heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM);
    const size_t psram_total = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);

    ESP_LOGI(TAG, "Internal RAM: %u KB free (min: %u KB) / %u KB total",
             static_cast<unsigned>(int_free / 1024),
             static_cast<unsigned>(int_min / 1024),
             static_cast<unsigned>(int_total / 1024));

    ESP_LOGI(TAG, "Octal PSRAM : %u KB free (min: %u KB) / %u KB total",
             static_cast<unsigned>(psram_free / 1024),
             static_cast<unsigned>(psram_min / 1024),
             static_cast<unsigned>(psram_total / 1024));
}

}  // namespace sdb