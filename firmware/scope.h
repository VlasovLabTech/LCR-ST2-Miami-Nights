#pragma once
#include "hal/hal.h"
#include "hal/ac_watch.h"

#if J1_LAB != 1 && J1_LAB != 2
#error "Choose J1_LAB=1 (control) or 2 (probe)"
#endif
// Compatible with T11. Snapshot with the exact J1/U/I frame, never at USB send time.
typedef struct {
    uint32_t hits;          // qualifying 1X apertures since reset
    int16_t last_mv;        // signed J1 on the latest hit
    uint16_t windows;       // complete guarded pairs since reset, modulo 65536
    uint16_t limit_mv;
    uint16_t flags;         // bit 0 OPEN, bit 1 this frame qualified for 1X
} GuardSample;
_Static_assert(sizeof(GuardSample)==12,"T11 scope extension");
typedef struct {
    AcMom burst;
    AcResult result;
    uint16_t fast[400]; // last 400 in the quiet aperture
} AcCapture;
typedef struct {
    uint16_t data[3][400];   // final U/I and J1 estimator block (quiet when armed)
    uint16_t edge[3][400];   // first U, I and J1 blocks (raw, before settling)
    uint16_t marked;         // immediately after the scheduled boundary
    uint16_t interval;
    GuardSample guard;
    AcCapture *capture;
} LabFrame;
_Static_assert(sizeof(LabFrame)%4==0,"aligned DMA copies");

// Single foreground owner. Never retain a HAL pointer across calls.
typedef struct {
    uint32_t seq,ms,step;
    uint16_t ref16,cal_q15;
    uint8_t base,gain,edge,flags;
} WaveInfo;
enum { WAVE_CLIP=1,WAVE_SYNC=2,WAVE_TRIGGER=100 };
void scope_wave(const WaveInfo *w,const uint16_t *samples);
void scope_cancel(void);
bool scope_request(const uint32_t words[12],uint32_t now);
bool scope_packet(uint32_t words[16],uint32_t now);
void scope_restart(void);
void scope_ac(const MeterPlan *,const HalSample *,const uint16_t *dac,
              unsigned points,unsigned adc_step,unsigned dac_step,unsigned blocks,
              const LabFrame *lab,uint32_t guard_info);
void scope_dc(uint16_t code,uint32_t ref_sum,uint32_t seq,const MeterPlan *);
