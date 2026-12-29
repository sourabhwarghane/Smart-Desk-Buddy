#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "diagnostics.hpp"
#include "system_manager.hpp"
#include "display_manager.hpp"
#include "face_animation.hpp"
#include "camera_manager.hpp"
#include "wifi_manager.hpp"
#include "wifi_secrets.hpp"
#include "cloud_api.hpp"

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

    // Start non-blocking Wi-Fi Station connection
    auto& wifi = sdb::WifiManager::instance();
    ESP_ERROR_CHECK(wifi.init(sdb::secrets::WIFI_SSID, sdb::secrets::WIFI_PASSWORD));

    // Wait up to 15s for Wi-Fi, then verify TLS HTTPS connectivity
    const EventBits_t bits = xEventGroupWaitBits(
        sys.event_group(),
        sdb::sys_bits::WIFI_CONNECTED,
        pdFALSE,
        pdTRUE,
        pdMS_TO_TICKS(15000));

    if (bits & sdb::sys_bits::WIFI_CONNECTED) {
        constexpr size_t RESP_BUF_SIZE = 2048;
        char* resp_buf = static_cast<char*>(heap_caps_malloc(RESP_BUF_SIZE, MALLOC_CAP_SPIRAM));
        if (resp_buf != nullptr) {
            int status = 0;
            if (sdb::CloudApi::instance().https_get("https://httpbin.org/get", resp_buf, RESP_BUF_SIZE, &status) == ESP_OK) {
                ESP_LOGI(TAG, "TLS test response (first 120 chars): %.120s", resp_buf);
            }
            heap_caps_free(resp_buf);
        }
    } else {
        ESP_LOGW(TAG, "Wi-Fi not connected within 15s; skipping TLS test");
    }

    sys.post_event(sdb::SystemEventType::BootComplete, 0);
    ESP_LOGI(TAG, "Bootstrap complete; handing off to FreeRTOS tasks");
}