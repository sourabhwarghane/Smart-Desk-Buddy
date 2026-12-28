#include "system_manager.hpp"

#include <cinttypes>
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "nvs_flash.h"
#include "diagnostics.hpp"

namespace sdb {

namespace {
constexpr const char* TAG           = "system_manager";
constexpr UBaseType_t TASK_PRIORITY = 5;
constexpr uint32_t TASK_STACK_BYTES = 4096;
constexpr BaseType_t TASK_CORE_ID   = 1;  // Core 1: Application & State Management
constexpr UBaseType_t QUEUE_LENGTH  = 16;
}  // namespace

SystemManager& SystemManager::instance() {
    static SystemManager inst;
    return inst;
}

esp_err_t SystemManager::init_nvs() {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition needs erase, reinitializing...");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    return ret;
}

esp_err_t SystemManager::init() {
    ESP_ERROR_CHECK(init_nvs());
    ESP_LOGI(TAG, "NVS flash initialized");

    event_group_ = xEventGroupCreate();
    if (event_group_ == nullptr) {
        ESP_LOGE(TAG, "Failed to create event group");
        return ESP_ERR_NO_MEM;
    }

    event_queue_ = xQueueCreate(QUEUE_LENGTH, sizeof(SystemEvent));
    if (event_queue_ == nullptr) {
        ESP_LOGE(TAG, "Failed to create event queue");
        return ESP_ERR_NO_MEM;
    }

    const BaseType_t ok = xTaskCreatePinnedToCore(
        &SystemManager::task_entry,
        "sys_mgr_task",
        TASK_STACK_BYTES,
        this,
        TASK_PRIORITY,
        &task_handle_,
        TASK_CORE_ID);

    if (ok != pdPASS) {
        ESP_LOGE(TAG, "Failed to create sys_mgr_task");
        return ESP_ERR_NO_MEM;
    }

    xEventGroupSetBits(event_group_, sys_bits::SYSTEM_READY);
    ESP_LOGI(TAG, "SystemManager initialized on Core %d", static_cast<int>(TASK_CORE_ID));
    return ESP_OK;
}

bool SystemManager::post_event(SystemEventType type, int32_t code, TickType_t timeout_ticks) {
    if (event_queue_ == nullptr) {
        return false;
    }
    const SystemEvent evt{type, code};
    return xQueueSend(event_queue_, &evt, timeout_ticks) == pdTRUE;
}

void SystemManager::task_entry(void* arg) {
    static_cast<SystemManager*>(arg)->task_loop();
}

void SystemManager::task_loop() {
    ESP_ERROR_CHECK(esp_task_wdt_add(nullptr));
    ESP_LOGI(TAG, "sys_mgr_task started and subscribed to TWDT");

    uint32_t health_ticks = 0;
    SystemEvent evt{};

    while (true) {
        // Wait up to 2s for an event; timeout triggers periodic health check + WDT feed
        if (xQueueReceive(event_queue_, &evt, pdMS_TO_TICKS(2000)) == pdTRUE) {
            switch (evt.type) {
                case SystemEventType::BootComplete:
                    ESP_LOGI(TAG, "Event: BootComplete (code=%" PRId32 ")", evt.code);
                    break;
                case SystemEventType::HealthCheck:
                    ESP_LOGI(TAG, "Event: HealthCheck");
                    Diagnostics::log_memory_status();
                    break;
                case SystemEventType::SafetyStop:
                    xEventGroupSetBits(event_group_, sys_bits::SAFETY_STOP);
                    ESP_LOGW(TAG, "Event: SAFETY_STOP latched (code=%" PRId32 ")", evt.code);
                    break;
                case SystemEventType::Error:
                    ESP_LOGE(TAG, "Event: Error (code=%" PRId32 ")", evt.code);
                    break;
            }
        } else {
            // Periodic 2-second housekeeping when queue is idle
            ++health_ticks;
            if ((health_ticks % 5) == 0) {  // Log memory every 10 seconds
                ESP_LOGI(TAG, "Periodic health check #%" PRIu32, health_ticks / 5);
                Diagnostics::log_memory_status();
            }
        }

        ESP_ERROR_CHECK(esp_task_wdt_reset());
    }
}

}  // namespace sdb