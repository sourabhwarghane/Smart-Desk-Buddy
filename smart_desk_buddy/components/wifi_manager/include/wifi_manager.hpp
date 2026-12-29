#pragma once

#include "esp_err.h"
#include "esp_event.h"

namespace sdb {

class WifiManager {
public:
    static WifiManager& instance();

    esp_err_t init(const char* ssid, const char* password);
    bool is_connected() const { return connected_; }

private:
    WifiManager() = default;

    static void event_handler(void* arg, esp_event_base_t event_base,
                              int32_t event_id, void* event_data);
    void handle_event(esp_event_base_t event_base, int32_t event_id, void* event_data);

    bool initialized_ = false;
    bool connected_   = false;
};

}  // namespace sdb