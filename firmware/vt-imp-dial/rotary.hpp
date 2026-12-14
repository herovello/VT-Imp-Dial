#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <soc/gpio_reg.h>
#include <soc/soc.h>

namespace rotary {

constexpr uint8_t kPhaseAPin = 7;
constexpr uint8_t kPhaseBPin = 8;

namespace detail {
struct Turn {
    int direction;
    uint32_t timestampUs;
};

static QueueHandle_t turns = nullptr;
static uint8_t previous = 3;
static uint8_t firstActive = 0;
static bool overlapped = false;
static bool haveTurn = false;
static uint32_t lastTurnUs = 0;

static uint8_t IRAM_ATTR levels() {
    // Read adjacent GPIOs 7 and 8 in a single snapshot. The idle level is 11.
    return (REG_READ(GPIO_IN_REG) >> kPhaseAPin) & 3u;
}

static void IRAM_ATTR changed() {
    const uint8_t current = levels();
    if (current == previous) return;

    if (previous == 3) {
        firstActive = current;
        overlapped = false;
    } else if (current == 0) {
        overlapped = true;
    } else if (current == 3 && firstActive != 0) {
        // Independent low pulses return straight to idle. A full quadrature
        // cycle passes through 00 and must leave on the opposite contact.
        const bool complete = !overlapped || previous != firstActive;
        const uint32_t now = micros();
        if (complete && (!haveTurn || now - lastTurnUs >= 4000u)) {
            // On this dial GPIO 8 goes low first on a clockwise turn (01).
            const Turn turn{firstActive == 1 ? 1 : -1, now};
            xQueueSendFromISR(turns, &turn, nullptr);
            lastTurnUs = now;
            haveTurn = true;
        }
        firstActive = 0;
    }
    previous = current;
}
}  // namespace detail

inline bool begin() {
    if (detail::turns) return true;
    detail::turns = xQueueCreate(64, sizeof(detail::Turn));
    if (!detail::turns) return false;
    pinMode(kPhaseAPin, INPUT_PULLUP);
    pinMode(kPhaseBPin, INPUT_PULLUP);
    detail::previous = detail::levels();
    attachInterrupt(kPhaseAPin, detail::changed, CHANGE);
    attachInterrupt(kPhaseBPin, detail::changed, CHANGE);
    return true;
}

inline bool next(int& direction, uint32_t& timestampUs) {
    detail::Turn turn;
    if (!detail::turns || xQueueReceive(detail::turns, &turn, 0) != pdTRUE) return false;
    direction = turn.direction;
    timestampUs = turn.timestampUs;
    return true;
}
}  // namespace rotary
