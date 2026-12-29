#include "cloud_api.hpp"

#include <algorithm>
#include <cstring>
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"

namespace sdb {

namespace {
constexpr const char* TAG = "cloud_api";
constexpr int HTTP_TIMEOUT_MS = 10000;

struct ResponseBuffer {
    char* data;
    size_t capacity;
    size_t length;
};

esp_err_t http_event_handler(esp_http_client_event_t* evt) {
    if (evt->event_id == HTTP_EVENT_ON_DATA && evt->user_data != nullptr && evt->data_len > 0) {
        auto* buf = static_cast<ResponseBuffer*>(evt->user_data);
        if (buf->length < buf->capacity - 1) {
            const size_t space_left = (buf->capacity - 1) - buf->length;
            const size_t to_copy = std::min(space_left, static_cast<size_t>(evt->data_len));
            std::memcpy(buf->data + buf->length, evt->data, to_copy);
            buf->length += to_copy;
            buf->data[buf->length] = '\0';
        }
    }
    return ESP_OK;
}
}  // namespace

CloudApi& CloudApi::instance() {
    static CloudApi inst;
    return inst;
}

esp_err_t CloudApi::https_get(const char* url, char* out_buf, size_t out_buf_size, int* out_status) {
    if (url == nullptr || out_buf == nullptr || out_buf_size < 2) {
        return ESP_ERR_INVALID_ARG;
    }

    out_buf[0] = '\0';
    ResponseBuffer resp{out_buf, out_buf_size, 0};

    esp_http_client_config_t cfg{};
    cfg.url               = url;
    cfg.method            = HTTP_METHOD_GET;
    cfg.timeout_ms        = HTTP_TIMEOUT_MS;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;  // Full TLS certificate verification
    cfg.event_handler     = http_event_handler;
    cfg.user_data         = &resp;

    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (client == nullptr) {
        ESP_LOGE(TAG, "Failed to initialize HTTP client");
        return ESP_FAIL;
    }

    const esp_err_t err = esp_http_client_perform(client);
    const int status    = esp_http_client_get_status_code(client);
    if (out_status != nullptr) {
        *out_status = status;
    }

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "HTTPS GET %s -> HTTP %d (%u bytes)",
                 url, status, static_cast<unsigned>(resp.length));
    } else {
        ESP_LOGE(TAG, "HTTPS GET %s failed: %s", url, esp_err_to_name(err));
    }

    esp_http_client_cleanup(client);
    return err;
}

}  // namespace sdb