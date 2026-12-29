#include "wifi_manager.hpp"

#include <cstring>
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "system_manager.hpp"

namespace sdb {

namespace {
constexpr const char* TAG = "wifi_manager";
}  // namespace

WifiManager& WifiManager::instance() {
    static WifiManager inst;
    return inst;
}

esp_err_t WifiManager::init(const char* ssid, const char* password) {
    if (initialized_) {
        return ESP_OK;
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &WifiManager::event_handler, this, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &WifiManager::event_handler, this, nullptr));

    wifi_config_t wifi_cfg{};
    std::strncpy(reinterpret_cast<char*>(wifi_cfg.sta.ssid), ssid, sizeof(wifi_cfg.sta.ssid) - 1);
    std::strncpy(reinterpret_cast<char*>(wifi_cfg.sta.password), password, sizeof(wifi_cfg.sta.password) - 1);
    wifi_cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    initialized_ = true;
    ESP_LOGI(TAG, "Wi-Fi STA initialized; connecting to '%s'...", ssid);
    return ESP_OK;
}

void WifiManager::event_handler(void* arg, esp_event_base_t event_base,
                                int32_t event_id, void* event_data) {
    static_cast<WifiManager*>(arg)->handle_event(event_base, event_id, event_data);
}

void WifiManager::handle_event(esp_event_base_t event_base, int32_t event_id, void* event_data) {
    auto* grp = SystemManager::instance().event_group();

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        connected_ = false;
        if (grp != nullptr) {
            xEventGroupClearBits(grp, sys_bits::WIFI_CONNECTED);
        }
        ESP_LOGW(TAG, "Wi-Fi disconnected; retrying...");
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        const auto* event = static_cast<const ip_event_got_ip_t*>(event_data);
        connected_ = true;
        if (grp != nullptr) {
            xEventGroupSetBits(grp, sys_bits::WIFI_CONNECTED);
        }
        ESP_LOGI(TAG, "Wi-Fi connected! IP: " IPSTR, IP2STR(&event->ip_info.ip));
    }
}

}  // namespace sdb