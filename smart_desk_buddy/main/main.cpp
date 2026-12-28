#include "esp_log.h"
#include "diagnostics.hpp"
#include "system_manager.hpp"

static constexpr const char* TAG = "app_main";

extern "C" void app_main(void) {
    sdb::Diagnostics::log_hardware_info();
    sdb::Diagnostics::log_memory_status();

    auto& sys = sdb::SystemManager::instance();
    ESP_ERROR_CHECK(sys.init());
    sys.post_event(sdb::SystemEventType::BootComplete, 0);

    ESP_LOGI(TAG, "Bootstrap complete; handing off to FreeRTOS tasks");
}