#include "face_animation.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_task_wdt.h"
#include "display_manager.hpp"

namespace sdb {

namespace {
constexpr const char* TAG           = "face_animation";
constexpr UBaseType_t TASK_PRIORITY = 4;
constexpr uint32_t TASK_STACK_BYTES = 4096;
constexpr BaseType_t TASK_CORE_ID   = 1;
constexpr UBaseType_t QUEUE_LENGTH  = 8;

// Off-screen canvas covering the eye region (270x170x2 = 91.8 KB in PSRAM)
constexpr int CANVAS_X = 25;
constexpr int CANVAS_Y = 35;
constexpr int CANVAS_W = 270;
constexpr int CANVAS_H = 170;

// Eye geometry relative to the canvas
constexpr int BASE_LEFT_X  = 40;
constexpr int BASE_RIGHT_X = 165;
constexpr int BASE_EYE_Y   = 35;
constexpr int EYE_W        = 65;
constexpr int EYE_H_NORMAL = 95;
constexpr int EYE_H_CLOSED = 8;

constexpr uint16_t COLOR_BG = DisplayManager::rgb565(0, 0, 0);

uint16_t color_for_expression(Expression expr) {
    switch (expr) {
        case Expression::Happy:     return DisplayManager::rgb565(0, 255, 160);
        case Expression::Surprised: return DisplayManager::rgb565(255, 220, 0);
        case Expression::Thinking:  return DisplayManager::rgb565(160, 120, 255);
        case Expression::Sleepy:    return DisplayManager::rgb565(80, 140, 220);
        case Expression::Neutral:
        default:                    return DisplayManager::rgb565(0, 220, 255);
    }
}
}  // namespace

FaceAnimation& FaceAnimation::instance() {
    static FaceAnimation inst;
    return inst;
}

esp_err_t FaceAnimation::init() {
    canvas_ = static_cast<uint16_t*>(
        heap_caps_malloc(static_cast<size_t>(CANVAS_W) * CANVAS_H * sizeof(uint16_t),
                         MALLOC_CAP_SPIRAM));
    if (canvas_ == nullptr) {
        ESP_LOGE(TAG, "Failed to allocate PSRAM face canvas");
        return ESP_ERR_NO_MEM;
    }

    cmd_queue_ = xQueueCreate(QUEUE_LENGTH, sizeof(Expression));
    if (cmd_queue_ == nullptr) {
        ESP_LOGE(TAG, "Failed to create expression queue");
        return ESP_ERR_NO_MEM;
    }

    const BaseType_t ok = xTaskCreatePinnedToCore(
        &FaceAnimation::task_entry,
        "face_anim_task",
        TASK_STACK_BYTES,
        this,
        TASK_PRIORITY,
        &task_handle_,
        TASK_CORE_ID);

    if (ok != pdPASS) {
        ESP_LOGE(TAG, "Failed to create face_anim_task");
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "FaceAnimation started on Core %d (PSRAM canvas: %u KB)",
             static_cast<int>(TASK_CORE_ID),
             static_cast<unsigned>((CANVAS_W * CANVAS_H * sizeof(uint16_t)) / 1024));
    return ESP_OK;
}

bool FaceAnimation::set_expression(Expression expr, TickType_t timeout_ticks) {
    if (cmd_queue_ == nullptr) {
        return false;
    }
    return xQueueSend(cmd_queue_, &expr, timeout_ticks) == pdTRUE;
}

void FaceAnimation::task_entry(void* arg) {
    static_cast<FaceAnimation*>(arg)->task_loop();
}

void FaceAnimation::draw_canvas_rect(int x, int y, int w, int h, uint16_t color) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(CANVAS_W, x + w);
    const int y1 = std::min(CANVAS_H, y + h);

    for (int row = y0; row < y1; ++row) {
        uint16_t* dst = canvas_ + (row * CANVAS_W) + x0;
        for (int col = x0; col < x1; ++col) {
            *dst++ = color;
        }
    }
}

void FaceAnimation::render_eyes(int offset_x, int offset_y, int eye_h, Expression expr) {
    // 1. Clear PSRAM canvas in memory (instant, zero flicker)
    std::memset(canvas_, 0, static_cast<size_t>(CANVAS_W) * CANVAS_H * sizeof(uint16_t));

    const uint16_t eye_color = color_for_expression(expr);
    const int clamped_h = std::clamp(eye_h, EYE_H_CLOSED, 115);
    const int y_top     = BASE_EYE_Y + offset_y + (EYE_H_NORMAL - clamped_h) / 2;
    const int left_x    = BASE_LEFT_X + offset_x;
    const int right_x   = BASE_RIGHT_X + offset_x;

    // 2. Draw both eyes into PSRAM canvas
    draw_canvas_rect(left_x, y_top, EYE_W, clamped_h, eye_color);
    draw_canvas_rect(right_x, y_top, EYE_W, clamped_h, eye_color);

    if (expr == Expression::Happy && clamped_h > 30) {
        draw_canvas_rect(left_x + 8, y_top + clamped_h - 22, EYE_W - 16, 22, COLOR_BG);
        draw_canvas_rect(right_x + 8, y_top + clamped_h - 22, EYE_W - 16, 22, COLOR_BG);
    } else if (expr == Expression::Sleepy && clamped_h > 25) {
        draw_canvas_rect(left_x, y_top, EYE_W, clamped_h / 2, COLOR_BG);
        draw_canvas_rect(right_x, y_top, EYE_W, clamped_h / 2, COLOR_BG);
    }

    // 3. Push the completed frame to the TFT in one DMA-streamed pass
    DisplayManager::instance().draw_bitmap(CANVAS_X, CANVAS_Y, CANVAS_W, CANVAS_H, canvas_);
}

void FaceAnimation::task_loop() {
    ESP_ERROR_CHECK(esp_task_wdt_add(nullptr));

    DisplayManager::instance().fill_screen(COLOR_BG);

    float cur_x = 0.0f;
    float cur_y = 0.0f;
    float target_x = 0.0f;
    float target_y = 0.0f;
    float cur_h = static_cast<float>(EYE_H_NORMAL);

    uint32_t frame = 0;
    uint32_t next_blink_frame = 80;
    uint32_t next_look_frame  = 110;
    int blink_step = 0;

    int last_drawn_x = 999;
    int last_drawn_y = 999;
    int last_drawn_h = -1;
    Expression last_drawn_expr = current_expr_;

    TickType_t last_wake = xTaskGetTickCount();

    while (true) {
        Expression new_expr{};
        while (xQueueReceive(cmd_queue_, &new_expr, 0) == pdTRUE) {
            if (new_expr != current_expr_) {
                current_expr_ = new_expr;
                ESP_LOGI(TAG, "Expression changed -> %u", static_cast<unsigned>(current_expr_));
            }
        }

        if (blink_step == 0 && frame >= next_blink_frame) {
            blink_step = 1;
            next_blink_frame = frame + 90 + (esp_random() % 100);
        }

        if (frame >= next_look_frame) {
            if (current_expr_ == Expression::Neutral || current_expr_ == Expression::Thinking) {
                target_x = static_cast<float>(static_cast<int>(esp_random() % 45) - 22);
                target_y = static_cast<float>(static_cast<int>(esp_random() % 23) - 11);
            } else {
                target_x = 0.0f;
                target_y = 0.0f;
            }
            next_look_frame = frame + 70 + (esp_random() % 100);
        }

        // Smooth exponential easing (fast start, gentle stop)
        cur_x += (target_x - cur_x) * 0.25f;
        cur_y += (target_y - cur_y) * 0.25f;
        if (std::abs(target_x - cur_x) < 0.5f) cur_x = target_x;
        if (std::abs(target_y - cur_y) < 0.5f) cur_y = target_y;

        float target_h = (current_expr_ == Expression::Surprised)
                             ? 115.0f
                             : static_cast<float>(EYE_H_NORMAL);

        if (blink_step > 0) {
            constexpr float BLINK_TARGETS[] = {50.0f, 8.0f, 8.0f, 55.0f, 95.0f};
            cur_h = BLINK_TARGETS[blink_step - 1];
            if (++blink_step > 5) {
                blink_step = 0;
            }
        } else {
            cur_h += (target_h - cur_h) * 0.30f;
            if (std::abs(target_h - cur_h) < 0.5f) cur_h = target_h;
        }

        const int draw_x = static_cast<int>(std::lround(cur_x));
        const int draw_y = static_cast<int>(std::lround(cur_y));
        const int draw_h = static_cast<int>(std::lround(cur_h));

        if (draw_x != last_drawn_x || draw_y != last_drawn_y ||
            draw_h != last_drawn_h || current_expr_ != last_drawn_expr) {
            render_eyes(draw_x, draw_y, draw_h, current_expr_);
            last_drawn_x = draw_x;
            last_drawn_y = draw_y;
            last_drawn_h = draw_h;
            last_drawn_expr = current_expr_;
        }

        ESP_ERROR_CHECK(esp_task_wdt_reset());
        ++frame;
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(30));  // Steady ~33 FPS
    }
}

}  // namespace sdb