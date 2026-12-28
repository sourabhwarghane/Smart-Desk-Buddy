#pragma once

#include <cstdint>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

namespace sdb {

enum class Expression : uint8_t {
    Neutral = 0,
    Happy,
    Surprised,
    Thinking,
    Sleepy,
};

class FaceAnimation {
public:
    static FaceAnimation& instance();

    esp_err_t init();
    bool set_expression(Expression expr, TickType_t timeout_ticks = 0);

private:
    FaceAnimation() = default;

    static void task_entry(void* arg);
    void task_loop();
    void draw_canvas_rect(int x, int y, int w, int h, uint16_t color);
    void render_eyes(int offset_x, int offset_y, int eye_h, Expression expr);

    QueueHandle_t cmd_queue_  = nullptr;
    TaskHandle_t task_handle_ = nullptr;
    uint16_t* canvas_         = nullptr;
    Expression current_expr_  = Expression::Neutral;
};

}  // namespace sdb