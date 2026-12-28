#pragma once

#include <cstdint>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"

namespace sdb {

// Global system status flags (shared across all components)
namespace sys_bits {
constexpr EventBits_t SYSTEM_READY   = (1U << 0);
constexpr EventBits_t WIFI_CONNECTED = (1U << 1);
constexpr EventBits_t SAFETY_STOP    = (1U << 2);
constexpr EventBits_t CAMERA_BUSY    = (1U << 3);
}  // namespace sys_bits

enum class SystemEventType : uint8_t {
    BootComplete = 0,
    HealthCheck,
    SafetyStop,
    Error,
};

struct SystemEvent {
    SystemEventType type;
    int32_t code;
};

class SystemManager {
public:
    static SystemManager& instance();

    esp_err_t init();
    bool post_event(SystemEventType type, int32_t code = 0, TickType_t timeout_ticks = 0);

    EventGroupHandle_t event_group() const { return event_group_; }

private:
    SystemManager() = default;
    static void task_entry(void* arg);
    void task_loop();
    esp_err_t init_nvs();

    EventGroupHandle_t event_group_ = nullptr;
    QueueHandle_t event_queue_      = nullptr;
    TaskHandle_t task_handle_       = nullptr;
};

}  // namespace sdb