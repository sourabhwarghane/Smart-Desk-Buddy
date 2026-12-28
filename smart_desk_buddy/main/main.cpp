#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "diagnostics.hpp"
#include "system_manager.hpp"
#include "display_manager.hpp"
#include "face_animation.hpp"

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

    sys.post_event(sdb::SystemEventType::BootComplete, 0);

    // Quick startup expression showcase, then settle into Neutral
    vTaskDelay(pdMS_TO_TICKS(3000));
    face.set_expression(sdb::Expression::Happy);
    vTaskDelay(pdMS_TO_TICKS(3000));
    face.set_expression(sdb::Expression::Surprised);
    vTaskDelay(pdMS_TO_TICKS(3000));
    face.set_expression(sdb::Expression::Thinking);
    vTaskDelay(pdMS_TO_TICKS(3000));
    face.set_expression(sdb::Expression::Sleepy);
    vTaskDelay(pdMS_TO_TICKS(3000));
    face.set_expression(sdb::Expression::Neutral);

    ESP_LOGI(TAG, "Bootstrap complete; handing off to FreeRTOS tasks");
}