#include "camera_manager.hpp"

#include "esp_log.h"

namespace sdb {

namespace {
constexpr const char* TAG = "camera_manager";

// Standard ESP32-S3-N16R8 CAM DVP pinout (pins 4-13, 15-18)
constexpr int PIN_PWDN  = -1;
constexpr int PIN_RESET = -1;
constexpr int PIN_XCLK  = 15;
constexpr int PIN_SIOD  = 4;
constexpr int PIN_SIOC  = 5;

constexpr int PIN_Y9    = 16;
constexpr int PIN_Y8    = 17;
constexpr int PIN_Y7    = 18;
constexpr int PIN_Y6    = 12;
constexpr int PIN_Y5    = 10;
constexpr int PIN_Y4    = 8;
constexpr int PIN_Y3    = 9;
constexpr int PIN_Y2    = 11;

constexpr int PIN_VSYNC = 6;
constexpr int PIN_HREF  = 7;
constexpr int PIN_PCLK  = 13;
}  // namespace

CameraManager& CameraManager::instance() {
    static CameraManager inst;
    return inst;
}

esp_err_t CameraManager::init() {
    if (initialized_) {
        return ESP_OK;
    }

    camera_config_t cfg{};
    cfg.pin_pwdn     = PIN_PWDN;
    cfg.pin_reset    = PIN_RESET;
    cfg.pin_xclk     = PIN_XCLK;
    cfg.pin_sccb_sda = PIN_SIOD;
    cfg.pin_sccb_scl = PIN_SIOC;

    cfg.pin_d7       = PIN_Y9;
    cfg.pin_d6       = PIN_Y8;
    cfg.pin_d5       = PIN_Y7;
    cfg.pin_d4       = PIN_Y6;
    cfg.pin_d3       = PIN_Y5;
    cfg.pin_d2       = PIN_Y4;
    cfg.pin_d1       = PIN_Y3;
    cfg.pin_d0       = PIN_Y2;

    cfg.pin_vsync    = PIN_VSYNC;
    cfg.pin_href     = PIN_HREF;
    cfg.pin_pclk     = PIN_PCLK;

    cfg.xclk_freq_hz = 20000000;  // 20 MHz XCLK for OV5640
    cfg.ledc_timer   = LEDC_TIMER_0;
    cfg.ledc_channel = LEDC_CHANNEL_0;

    cfg.pixel_format = PIXFORMAT_JPEG;
    cfg.frame_size   = FRAMESIZE_QVGA;  // 320x240 for fast, low-memory capture
    cfg.jpeg_quality = 12;              // 0-63 (lower = higher quality)
    cfg.fb_count     = 1;               // Single PSRAM buffer for on-demand capture
    cfg.fb_location  = CAMERA_FB_IN_PSRAM;
    cfg.grab_mode    = CAMERA_GRAB_WHEN_EMPTY;

    const esp_err_t err = esp_camera_init(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Camera init failed: %s (0x%x)", esp_err_to_name(err), err);
        return err;
    }

    sensor_t* sensor = esp_camera_sensor_get();
    if (sensor != nullptr) {
        ESP_LOGI(TAG, "Camera initialized — Sensor PID: 0x%04x", sensor->id.PID);
    }

    initialized_ = true;
    return ESP_OK;
}

camera_fb_t* CameraManager::capture_frame() {
    if (!initialized_) {
        ESP_LOGW(TAG, "capture_frame() called before init");
        return nullptr;
    }
    camera_fb_t* fb = esp_camera_fb_get();
    if (fb == nullptr) {
        ESP_LOGE(TAG, "Frame capture failed (timeout or DMA error)");
    }
    return fb;
}

void CameraManager::release_frame(camera_fb_t* fb) {
    if (fb != nullptr) {
        esp_camera_fb_return(fb);
    }
}

esp_err_t CameraManager::test_capture() {
    camera_fb_t* fb = capture_frame();
    if (fb == nullptr) {
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Captured JPEG frame: %ux%u, %u bytes (PSRAM)",
             static_cast<unsigned>(fb->width),
             static_cast<unsigned>(fb->height),
             static_cast<unsigned>(fb->len));

    release_frame(fb);
    return ESP_OK;
}

}  // namespace sdb