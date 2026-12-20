#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define GP26 26
#define GP27 27
#define GP28 28
#define QMK_KEYBOARD_H "qmk_mock.h"
#define PROGMEM
#define MATRIX_ROWS 1
#define MATRIX_COLS 3
#define LAYOUT(a,b,c) {{a,b,c}}
#define SAFE_RANGE 0x7e00
#define JOYSTICK_AXIS_COUNT 6
#define EECONFIG_USER_DATA_SIZE 64
#define JOYSTICK_AXIS_VIRTUAL {0}
typedef uint8_t pin_t;
typedef struct { int unused; } joystick_config_t;
typedef struct { struct {bool pressed;} event; } keyrecord_t;
uint16_t analogReadPin(pin_t pin);
void joystick_set_axis(uint8_t idx, int16_t v);
void joystick_flush(void);
void register_joystick_button(uint8_t i);
void unregister_joystick_button(uint8_t i);
void register_code(uint8_t i);
void unregister_code(uint8_t i);
uint32_t timer_read32(void);
uint32_t timer_elapsed32(uint32_t t);
void raw_hid_send(uint8_t *d,uint8_t l);
void eeconfig_read_user_datablock(void *d, uint32_t offset,uint32_t len);
void eeconfig_update_user_datablock(const void *d,uint32_t offset,uint32_t len);
