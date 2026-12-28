#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "diagnostics.hpp"
#include "system_manager.hpp"
#include "display_manager.hpp"
#include "face_animation.hpp"
#include "camera_manager.hpp"

static constexpr const char* TAG = "app_main";

extern "C" void app_main(void) {
    sdb::Diagnostics::log_hardware_info();
    sdb::Diagnostics::log_memory_status();

    auto& sys = sdb::SystemManager::instance();
    ESP_ERROR_CHECK(sys.init());

    auto& disp = sdb::DisplayManager::instance();
    ESP_ERROR_CHECK(disp.init());

    auto& face = sdb::FaceAnimation::instance();
    ESP_ERROR_CHECK(face.init());

    // Initialize OV5640 camera and verify a single JPEG capture into PSRAM
    auto& cam = sdb::CameraManager::instance();
    if (cam.init() == ESP_OK) {
        cam.test_capture();
    } else {
        ESP_LOGW(TAG, "Continuing without camera — check ribbon seating or pinout");
    }

    sys.post_event(sdb::SystemEventType::BootComplete, 0);
    ESP_LOGI(TAG, "Bootstrap complete; handing off to FreeRTOS tasks");
}