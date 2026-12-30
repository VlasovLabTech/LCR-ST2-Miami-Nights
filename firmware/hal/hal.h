#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../meter/meter.h"

#define HAL_HZ 144000000u
// HAL-only tag, never part of the estimator plan or saved settings.
enum { LAB_LCR=3 };
enum { HAL_PREV=1, HAL_NEXT=2, HAL_CENTER=4, HAL_HOLD=8, HAL_MENU=16 };
bool hal_init(void); // before SysTick, with IRQs masked
void hal_feed(void); // inherited watchdog
unsigned hal_keys(void); // raw, remap PREV and NEXT if rotated
bool hal_right(void); // true if tips on right, poll in foreground
bool hal_moved(void); // movement in the last successful axis poll
typedef struct { int16_t xyz[3]; uint8_t address,valid; } HalMotion;
HalMotion hal_motion(void);
uint32_t hal_jitter(void); // variation for cosmetic choices, no extra sensor reads
bool hal_vbus(void);
bool hal_charging(void);
void hal_power_hold(bool enabled);
uint16_t hal_battery_mv(void); // synchronous, 0 on ADC failure
void hal_brightness(unsigned percent);
void hal_tone(unsigned hz); // 0 off
void hal_pitch(unsigned divider); // 1.44 MHz / divider, zero mutes
void hal_volume(unsigned step); // 0 silent, 1..10
bool hal_rotate(bool right);
bool hal_lcd(unsigned x,unsigned y,const uint16_t *rgb565,unsigned n);
bool hal_lcd_sleep(void);
bool hal_lcd_wake(void);
bool hal_lcd_on(void);
uint32_t hal_lcd_errors(void);
void hal_off(void);
bool hal_flash_erase(uint32_t addr);
bool hal_flash_write(uint32_t addr,const void *src,size_t bytes);
void DMA1_Channel1_IRQHandler(void);

typedef struct {
    const uint16_t *u,*i,*j1; // valid until next hal_read or hal_stop
    float volts; // signed DC before calibration when wave == 4
    uint32_t seq;
} HalSample;
bool hal_plan(const MeterPlan *p); // copies, idempotent on identical plan
bool hal_read(HalSample *s); // false if no fresh frame, nonblocking, including DC
void hal_stop(void);
enum { DC_OK, DC_TRIP, DC_REF_ERROR };
enum { DC_ABSOLUTE_MV=2500 };
void hal_guard_set(bool enabled); // converters stopped. OFF outside guarded RLC
unsigned hal_guard_status(void);
bool hal_guard_open(void); // current paired U/I verdict, also stops a sounding pulse
int hal_guard_warning(void); // signed DC mV or positive RMS mV, advisory only
bool hal_guard_ac(void);
void hal_guard_poll(void);
typedef struct {
    int32_t delta; // J1 minus PA2, scaled by 16 * samples per cycle
    uint16_t ref16,mv;
    uint8_t fi,level;
    int32_t previous; // preceding quiet segment
    int32_t ac_peak16; // signed supported peak in 1/16 code units, zero for ABS/1X
    uint16_t shunt;
    uint8_t gu,gi;
    uint32_t ac_flags;
    uint32_t stamp,ac_warnings,ac_trips;
    const uint16_t *j1; // frozen DMA copy until acknowledge
    const void *pair; // matching LabFrame for 1X/AC, NULL for ABS
} GuardTrace;
const GuardTrace *hal_guard_trace(void); // immutable from trip until MENU
void hal_guard_ack(void); // explicit return to HOME only
uint32_t hal_misses(void);
enum { TRACE_COLUMNS=250,TRACE_WINDOWS=4 };
typedef struct {
    uint32_t since;
    unsigned head;
    int32_t sum[TRACE_COLUMNS];
    int16_t lo[TRACE_COLUMNS],hi[TRACE_COLUMNS],last[TRACE_COLUMNS];
    int16_t raw_lo[TRACE_COLUMNS],raw_hi[TRACE_COLUMNS]; // unsmoothed peaks
    uint16_t n[TRACE_COLUMNS];
} TrendTrace;
TrendTrace *hal_trend_memory(void);
enum { WAVE_N=400, WAVE_RING=6*WAVE_N };
bool hal_wave_start(unsigned step,unsigned gain,uint16_t *ref16);
int hal_wave_read(const uint16_t **data);
uint16_t *hal_wave_held(void);
