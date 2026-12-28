#pragma once

#include <cstddef>
#include "esp_camera.h"
#include "esp_err.h"

namespace sdb {

class CameraManager {
public:
    static CameraManager& instance();

    esp_err_t init();
    bool is_initialized() const { return initialized_; }

    // Captures a single JPEG frame; caller must call release_frame() when done
    camera_fb_t* capture_frame();
    void release_frame(camera_fb_t* fb);

    // Quick self-test: captures one frame, logs size/dimensions, and releases it
    esp_err_t test_capture();

private:
    CameraManager() = default;
    bool initialized_ = false;
};

}  // namespace sdb