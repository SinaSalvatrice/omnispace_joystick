#include <assert.h>
#include <stdio.h>
#include "qmk_mock.h"
static uint16_t adc[3]={500,510,520};
static int16_t axes[6];
static uint16_t joy;
static uint8_t response[32], flash[64];
static uint32_t now;
uint16_t analogReadPin(pin_t pin){return adc[pin-26];}
void joystick_set_axis(uint8_t i,int16_t v){axes[i]=v;}
void joystick_flush(void){}
void register_joystick_button(uint8_t i){joy|=1u<<i;}
void unregister_joystick_button(uint8_t i){joy&=~(1u<<i);}
void register_code(uint8_t i){(void)i;}
void unregister_code(uint8_t i){(void)i;}
uint32_t timer_read32(void){return now;}
uint32_t timer_elapsed32(uint32_t t){return now-t;}
void raw_hid_send(uint8_t *d,uint8_t l){assert(l==32);memcpy(response,d,l);}
void eeconfig_read_user_datablock(void *d,uint32_t off,uint32_t l){memcpy(d,flash+off,l);}
void eeconfig_update_user_datablock(const void *d,uint32_t off,uint32_t l){memcpy(flash+off,d,l);}
#include "../keyboards/handwired/omnispace/keymaps/default/keymap.c"
static void tick(unsigned n){while(n--){now+=5;housekeeping_task_user();}}
static void cmd(uint8_t op,uint8_t a,uint8_t b,uint8_t c){uint8_t d[32]={0x4f,0x53,1,op,42,0,a,b,c};raw_hid_receive(d,32);assert(response[3]==op&&response[4]==42);}
int main(void){
    eeconfig_init_user_datablock();keyboard_post_init_user();tick(110);
    assert(cfg.axis[0].center==500&&cfg.axis[1].center==510&&cfg.axis[2].center==520);
    cmd(1,0,0,0); assert(!response[5]&&response[16]==3);
    cmd(2,0,0,0); assert(get16(response+6)==500);
    adc[0]=1023;tick(50);assert(axes[0]>2000&&axes[3]==0);
    cmd(8,1,0,0);tick(1);assert(axes[0]==0&&axes[3]>2000);
    keyrecord_t e={.event={.pressed=true}};
    process_record_user(OS_B1,&e);assert(joy==1);
    e.event.pressed=false;process_record_user(OS_B1,&e);assert(joy==0);
    encoder_update_user(0,true);tick(1);assert(joy==8);
    tick(12);assert(joy==0);assert(enc_cw==1);
    cmd(6,0,3,0);assert(!response[5]);
    e.event.pressed=true;process_record_user(OS_B1,&e);assert(bank==0);
    e.event.pressed=false;process_record_user(OS_B1,&e);
    cmd(6,9,0,0);assert(response[5]==1);
    cmd(7,0,0,0);assert(!response[5]);
    memset(&cfg,0,sizeof(cfg));keyboard_post_init_user();assert(cfg.bind[0].type==ACT_BANK);
    puts("Mock firmware: startup, axes, bank, buttons, encoder, Raw HID, persistence passed.");
}
