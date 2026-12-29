#pragma once

#include <cstddef>
#include "esp_err.h"

namespace sdb {

class CloudApi {
public:
    static CloudApi& instance();

    // Performs a TLS-verified HTTPS GET into caller's buffer (null-terminated)
    esp_err_t https_get(const char* url, char* out_buf, size_t out_buf_size, int* out_status = nullptr);

private:
    CloudApi() = default;
};

}  // namespace sdb