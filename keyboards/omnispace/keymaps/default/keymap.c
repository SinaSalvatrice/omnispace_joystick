#include QMK_KEYBOARD_H
#include "analog.h"
#include "joystick.h"
#include "raw_hid.h"
#include "eeconfig.h"
#include "timer.h"
#include "axis.h"
#include <string.h>

enum { ACT_NONE, ACT_JOY, ACT_KEY, ACT_BANK };
typedef struct { uint8_t type, value; } binding_t;
typedef struct {
    uint32_t magic;
    axis_cfg_t axis[3];
    binding_t bind[5]; // head, button2, button3, CW, CCW
} settings_t;
#define MAGIC 0x4F530101u
_Static_assert(sizeof(settings_t) <= EECONFIG_USER_DATA_SIZE, "EEPROM settings too large");
static settings_t cfg;
static const pin_t pins[3] = {GP28, GP27, GP26};
static uint16_t raw[3], filtered[3];
static int16_t scaled[3];
static int32_t smooth[3];
static uint8_t bank, buttons, js_refs[16], key_refs[256];
static uint32_t sample_time, pulse_time, start_time;
static uint16_t enc_cw, enc_ccw;
static binding_t held[3];
static binding_t queue[32], pulse;
static uint8_t q_read, q_write, pulse_state;
static bool initialized, first_boot;

joystick_config_t joystick_axes[JOYSTICK_AXIS_COUNT] = {
    JOYSTICK_AXIS_VIRTUAL, JOYSTICK_AXIS_VIRTUAL, JOYSTICK_AXIS_VIRTUAL,
    JOYSTICK_AXIS_VIRTUAL, JOYSTICK_AXIS_VIRTUAL, JOYSTICK_AXIS_VIRTUAL
};
enum custom_keycodes { OS_B1 = SAFE_RANGE, OS_B2, OS_B3 };
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [0] = LAYOUT(OS_B1, OS_B2, OS_B3)
};

static void defaults(void) {
    memset(&cfg, 0, sizeof(cfg));
    cfg.magic = MAGIC;
    for (uint8_t i=0; i<3; ++i) {
        cfg.axis[i] = (axis_cfg_t){0,512,1023,18,100,0,{i,(uint8_t)(i+3)}};
    }
    for (uint8_t i=0; i<5; ++i) cfg.bind[i] = (binding_t){ACT_JOY,i};
}
static bool bind_valid(binding_t b) {
    return (b.type == ACT_NONE && b.value == 0) || (b.type == ACT_JOY && b.value < 16) ||
        (b.type == ACT_KEY && ((b.value >= 4 && b.value <= 0x73) ||
         (b.value >= 0xE0 && b.value <= 0xE7))) ||
        (b.type == ACT_BANK && b.value == 0);
}
static bool settings_valid(void) {
    if (cfg.magic != MAGIC) return false;
    for (uint8_t i=0; i<3; ++i) if (!axis_valid(cfg.axis[i])) return false;
    for (uint8_t i=0; i<5; ++i) if (!bind_valid(cfg.bind[i])) return false;
    return true;
}
void eeconfig_init_user_datablock(void) {
    defaults();
    // mark uncalibrated flash so first start measures the actual center
    cfg.magic = 0;
    eeconfig_update_user_datablock(&cfg, 0, sizeof(cfg));
}
void keyboard_post_init_user(void) {
    eeconfig_read_user_datablock(&cfg, 0, sizeof(cfg));
    first_boot = !settings_valid();
    if (first_boot) defaults();
    start_time = timer_read32();
}

static void act(binding_t b, bool down) {
    switch (b.type) {
        case ACT_JOY:
            if (down) { if (js_refs[b.value]++ == 0) register_joystick_button(b.value); }
            else if (js_refs[b.value] && --js_refs[b.value] == 0) unregister_joystick_button(b.value);
            break;
        case ACT_KEY:
            if (down) { if (key_refs[b.value]++ == 0) register_code(b.value); }
            else if (key_refs[b.value] && --key_refs[b.value] == 0) unregister_code(b.value);
            break;
        case ACT_BANK: if (down) bank ^= 1; break;
        default: break;
    }
}
bool process_record_user(uint16_t code, keyrecord_t *record) {
    if (code < OS_B1 || code > OS_B3) return true;
    uint8_t i = code - OS_B1;
    if (record->event.pressed) {
        buttons |= 1u << i;
        held[i] = cfg.bind[i];
        act(held[i], true);
    } else {
        buttons &= ~(1u << i);
        act(held[i], false);
    }
    return false;
}
bool encoder_update_user(uint8_t index, bool cw) {
    if (index != 0) return true;
    if (cw) ++enc_cw; else ++enc_ccw;
    uint8_t next = (q_write + 1) % 32;
    if (next != q_read) {
        queue[q_write] = cfg.bind[cw ? 3 : 4];
        q_write = next;
    }
    return false;
}

static void read_axes(void) {
    for (uint8_t i=0; i<3; ++i) {
        uint16_t v = analogReadPin(pins[i]);
        raw[i] = v;
        if (v > ADC_MAX_VALUE) v = ADC_MAX_VALUE;
        if (!initialized) smooth[i] = (int32_t)v * 16;
        else smooth[i] += ((int32_t)v * 16 - smooth[i]) / 4;
        filtered[i] = (uint16_t)((smooth[i] + 8) / 16);
    }
    initialized = true;
}

static void publish_axes(void) {
    int16_t out[6] = {0};
    for (uint8_t i=0; i<3; ++i) {
        scaled[i] = scale_axis(cfg.axis[i], filtered[i]);
        uint8_t target = cfg.axis[i].target[bank];
        if (target < 6) {
            // If two physical inputs share an output, take the strongest.
            int16_t old = out[target], v = scaled[i];
            if ((v < 0 ? -v : v) >= (old < 0 ? -old : old)) out[target] = v;
        }
    }
    for (uint8_t i=0; i<6; ++i) joystick_set_axis(i,out[i]);
    joystick_flush();
}

void housekeeping_task_user(void) {
    if (timer_elapsed32(sample_time) >= 5) {
        sample_time = timer_read32();
        read_axes();
        if (first_boot && timer_elapsed32(start_time) >= 500) {
            for (uint8_t i=0; i<3; ++i) {
                axis_cfg_t candidate = cfg.axis[i];
                candidate.center = filtered[i];
                if (axis_valid(candidate)) cfg.axis[i] = candidate;
            }
            first_boot = false;
        }
        if (!first_boot) publish_axes();
    }
    if (pulse_state == 1 && timer_elapsed32(pulse_time) >= 30) {
        act(pulse,false); pulse_state=2; pulse_time=timer_read32();
    }
    if (pulse_state == 2 && timer_elapsed32(pulse_time) >= 20) pulse_state=0;
    if (!pulse_state && q_read != q_write) {
        pulse=queue[q_read]; q_read=(q_read+1)%32;
        act(pulse,true); pulse_time=timer_read32(); pulse_state=1;
    }
}

static uint16_t get16(const uint8_t *p) { return p[0] | ((uint16_t)p[1]<<8); }
static void put16(uint8_t *p, uint16_t v) { p[0]=v&255; p[1]=v>>8; }
static void encode_axis(uint8_t *p, axis_cfg_t a) {
    put16(p,a.low); put16(p+2,a.center); put16(p+4,a.high);
    put16(p+6,a.deadzone); put16(p+8,a.gain);
    p[10]=a.invert; p[11]=a.target[0]; p[12]=a.target[1];
}
static axis_cfg_t decode_axis(const uint8_t *p) {
    return (axis_cfg_t){get16(p),get16(p+2),get16(p+4),get16(p+6),
        get16(p+8),p[10],{p[11],p[12]}};
}
void raw_hid_receive(uint8_t *d, uint8_t len) {
    if (len != 32 || d[0]!=0x4F || d[1]!=0x53 || d[2]!=1) return;
    uint8_t r[32]={0x4F,0x53,1,d[3],d[4],0};
    uint8_t *p=d+6, *o=r+6;
    switch (d[3]) {
        case 1: // INFO
            memcpy(o,"OmniSpace",9); o[10]=3; o[11]=3; o[12]=1; o[13]=6;
            put16(o+14,ADC_MAX_VALUE); put16(o+16,HID_MAX_VALUE);
            break;
        case 2: // LIVE
            for (uint8_t i=0;i<3;i++) {
                put16(o+2*i,raw[i]); put16(o+6+2*i,filtered[i]);
                put16(o+12+2*i,(uint16_t)scaled[i]);
            }
            o[18]=buttons; o[19]=bank;
            put16(o+20,enc_cw); put16(o+22,enc_ccw);
            o[24]=first_boot; o[25]=initialized; break;
        case 3: // GET_AXIS
            if (p[0]>=3) {r[5]=1;break;}
            o[0]=p[0]; encode_axis(o+1,cfg.axis[p[0]]); break;
        case 4: { // SET_AXIS
            axis_cfg_t a=decode_axis(p+1);
            if (p[0]>=3 || !axis_valid(a)) {r[5]=1;break;}
            cfg.axis[p[0]]=a; first_boot=false; break;
        }
        case 5: // GET_BIND
            if(p[0]>=5) {r[5]=1;break;}
            o[0]=p[0]; o[1]=cfg.bind[p[0]].type; o[2]=cfg.bind[p[0]].value; break;
        case 6: { // SET_BIND
            binding_t b={p[1],p[2]};
            if(p[0]>=5 || !bind_valid(b)) {r[5]=1;break;}
            cfg.bind[p[0]]=b; break;
        }
        case 7: // SAVE
            if(first_boot) {r[5]=2;break;}
            eeconfig_update_user_datablock(&cfg,0,sizeof(cfg)); break;
        case 8: // SET_BANK
            if(p[0]>1) {r[5]=1;break;}
            bank=p[0]; break;
        case 9: // CENTER
            if(!initialized || first_boot) {r[5]=2;break;}
            for(uint8_t i=0;i<3;i++) {
                axis_cfg_t a=cfg.axis[i]; a.center=filtered[i];
                if (!axis_valid(a)) {r[5]=1;break;}
            }
            if (!r[5]) for(uint8_t i=0;i<3;i++) cfg.axis[i].center=filtered[i];
            break;
        case 10: // DEFAULTS (RAM only)
            defaults(); bank=0; first_boot=true; start_time=timer_read32();
            for(uint8_t i=0;i<6;i++) joystick_set_axis(i,0);
            joystick_flush(); break;
        case 11: { // PINS (live ADC0..3 + GPIO0..29)
            static const pin_t adc_pins[4] = {GP26, GP27, GP28, GP29};
            static const pin_t all_gpios[30] = {
                GP0, GP1, GP2, GP3, GP4, GP5, GP6, GP7, GP8, GP9,
                GP10, GP11, GP12, GP13, GP14, GP15, GP16, GP17, GP18, GP19,
                GP20, GP21, GP22, GP23, GP24, GP25, GP26, GP27, GP28, GP29
            };
            for (uint8_t i = 0; i < 4; ++i) {
                int16_t v = analogReadPin(adc_pins[i]);
                put16(o + 2 * i, v < 0 ? 0 : (uint16_t)v);
            }
            uint32_t gpio_mask = 0;
            for (uint8_t i = 0; i < 30; ++i) {
                if (gpio_read_pin(all_gpios[i])) gpio_mask |= (1u << i);
            }
            put16(o + 8, (uint16_t)(gpio_mask & 0xFFFFu));
            put16(o + 10, (uint16_t)(gpio_mask >> 16));
            o[12] = buttons;
            put16(o + 13, enc_cw);
            put16(o + 15, enc_ccw);
            static const pin_t dir_pins[MATRIX_ROWS][MATRIX_COLS] = DIRECT_PINS;
            static const pin_t enc_a[] = ENCODER_A_PINS;
            static const pin_t enc_b[] = ENCODER_B_PINS;
            o[17] = (uint8_t)pins[0]; o[18] = (uint8_t)pins[1]; o[19] = (uint8_t)pins[2];
            o[20] = (uint8_t)dir_pins[0][0]; o[21] = (uint8_t)dir_pins[0][1]; o[22] = (uint8_t)dir_pins[0][2];
            o[23] = (uint8_t)enc_a[0]; o[24] = (uint8_t)enc_b[0];
            break;
        }
        default: r[5]=3; break;
    }
    raw_hid_send(r,32);
}
