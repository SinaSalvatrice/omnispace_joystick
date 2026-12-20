#include QMK_KEYBOARD_H
#include "joystick.h"

// RP2040 ADC range is normally 0..4095. Adjust rest/endpoints after measuring.
// Swapping the first and last numeric arguments reverses an axis.
joystick_config_t joystick_axes[JOYSTICK_AXIS_COUNT] = {
    JOYSTICK_AXIS_IN(GP26, 0, 2048, 4095), // X
    JOYSTICK_AXIS_IN(GP27, 0, 2048, 4095), // Y
    JOYSTICK_AXIS_IN(GP28, 0, 2048, 4095)  // Twist
};

// Top button between GP14 and GP15, treated as a one-key matrix.
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [0] = LAYOUT(JS_0)
};
