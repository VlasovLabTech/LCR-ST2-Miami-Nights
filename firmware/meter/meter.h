#ifndef ST2_METER_H
#define ST2_METER_H
#include <stdint.h>

/* Single foreground owner. Inputs are complete, synchronized blocks.
 * Never call the estimator on duplicate DMA events or partial pairs. */
enum { M_AUTO, M_R, M_C, M_L, M_D, M_V };
enum { M_FNIRSI, M_VLASOV };
// The coefficients in hybrid() were fitted only at this operating point.
enum { VL_FI=4, VL_LEVEL=1, VL_U=32, VL_I=1, VL_REF=100, VL_PAIRS=24 };
static inline int vl_supported(unsigned fi,unsigned level){
    return fi==VL_FI && level==VL_LEVEL;
}
/* Same acceptance window for a measured reference and the VL normalizer. */
static inline int cal_reference_ok(float z,float ref){
    return z>=ref*.25f && z<=ref*3.f;
}
enum { VL_NORMAL, VL_RANGE, VL_NO_CAL, VL_WEAK };
enum { M_FAST, M_ADAPTIVE, M_PRECISION };
enum { M_SINE, M_NARROW, M_WIDE, M_PROBE, M_DC };
enum { M_AC_J1=2 }; /* side tag on the D continuity sine for J1 sampling */
enum { M_DC_EVENT=1 }; /* side tag for DC voltage threshold sessions */
enum { M_BUSY, M_OK, M_OPEN, M_LIMIT, M_ADJ, M_MEM };
/* Existing ST2B IQ bit identifies VL without the fitted 100 kHz/0.6 V transform. */
enum { M_EST=1, M_SBD=2, M_LOW=4, M_CONT=8, M_BEEP=16, M_HYB=32,
       M_SMOOTH=128, M_PARALLEL=256, M_NEW=512, M_IQ=1024, M_STALE=1u<<15 };
enum { M_VL_RESULT=M_HYB|M_IQ };
typedef struct {
    uint8_t fi,level,gu,gi,wave,side; /* 100..100k, 1/.6/.3/.1 V, actual gains */
    uint16_t ref,amp;                 /* 100/10000 ohms, DAC excursion */
} MeterPlan;
/* Last accepted input window, before AGC changes the next plan. */
typedef struct {
    uint32_t ms;
    uint16_t ref;
    uint8_t gu,gi;
    uint16_t u_lo,u_hi,i_lo,i_hi;
    uint8_t fi,level,mode,clip;
} MeterWindow;
MeterWindow meter_window(void);
uint32_t meter_recoveries(void);
typedef struct {
    uint8_t mode,status,reverse,vl_reason; /* internally distinguish range from bad data */
    uint16_t flags;
    uint8_t if_shortfall, projected; /* D only. Actual IF stays in ifwd. */
    float value,raw;         /* SI, filtered and pre-filter, V signed */
    float r,c,l,z,x,d,q,theta; /* selected model R/C/L, |Z|, signed Xs, degrees */
    float ifwd,irev,vrev;    /* A, A, V; 0 if unavailable */
    float uncal;             /* uncalibrated ohms or DC volts */
    float rs,rp,ls,lp,cs,cp; /* series, parallel in SI */
    float open_c,short_l;    /* raw Cp(F), Ls(H), use with uncal for CAL */
} MeterResult;
typedef struct {
    float z[20][10],c_uF[20],l_mH[20],dc;
    uint32_t mask;
} MeterCal;
extern const uint32_t meter_hz[5];
/* Select active then reserve at NULL. Return 0=nominal, 1=active, 2=reserve,
 * 3=user-provided table. Keep the table alive throughout acquisition. */
unsigned meter_calibration(const void *table);
const MeterCal *meter_table(void);
void meter_start(unsigned mode,unsigned fi,unsigned level,unsigned method,unsigned speed);
/* Opt in after start only for the manual LCR page, never CAL or SORT. */
void meter_enable_manual(void);
/* SWEEP qualifies OPEN and the sign of X, keeping the FN acquisition plan. */
void meter_enable_sweep(void);
float meter_open_ceiling(unsigned fi,unsigned level);
void meter_fixed_iq(unsigned gu,unsigned gi,int fitted);
unsigned meter_result_timeout(void);
const MeterPlan *meter_plan(void);
void meter_dac(const MeterPlan *plan,uint16_t out[400]);
/* NULL means accumulating. Copy result and plan before feeding next block.
 * Re-arm when plan changes (first buffers discarded internally). */
const MeterResult *meter_feed(const uint16_t *u,const uint16_t *i,const uint16_t *j1,uint32_t ms);
const MeterResult *meter_voltage_raw(float volts,uint32_t ms);
const MeterResult *meter_voltage(float volts,uint32_t ms);
const MeterResult *meter_contact(const uint16_t *u,const uint16_t *i,unsigned returning);
void meter_busy(uint32_t ms);
#endif
