#pragma once
#include <stdint.h>
#include <stdbool.h>

// QMK analogReadPin default ADC resolution is 10 bits.
#define ADC_MAX_VALUE 1023u
#define HID_MAX_VALUE 2047
typedef struct {
    uint16_t low, center, high, deadzone, gain; // gain in percent
    uint8_t invert, target[2]; // 0..5, or 255 for disabled
} axis_cfg_t;

static inline bool axis_valid(axis_cfg_t a) {
    return a.high <= ADC_MAX_VALUE && a.low < a.center && a.center < a.high &&
        a.deadzone < a.center - a.low && a.deadzone < a.high - a.center &&
        a.gain >= 25 && a.gain <= 300 && a.invert <= 1 &&
        (a.target[0] < 6 || a.target[0] == 255) &&
        (a.target[1] < 6 || a.target[1] == 255);
}

static inline int16_t scale_axis(axis_cfg_t a, uint16_t raw) {
    if (!axis_valid(a)) return 0;
    int32_t d = (int32_t)raw - a.center;
    int32_t magnitude = d < 0 ? -d : d;
    if (magnitude <= a.deadzone) return 0;
    int32_t span = d < 0 ? a.center - a.low : a.high - a.center;
    int32_t y = (magnitude - a.deadzone) * HID_MAX_VALUE * a.gain /
                ((span - a.deadzone) * 100);
    if (y > HID_MAX_VALUE) y = HID_MAX_VALUE;
    return (d < 0) != (a.invert != 0) ? -y : y;
}
