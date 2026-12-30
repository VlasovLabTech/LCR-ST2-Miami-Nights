#include "regs.h"
#include "../scope.h"
#include <string.h>

/* TMR2 updates the excitation. TMR1 samples 200 points per period,
   40 at 100 kHz. Both timers run at HCLK. Divisors include the +1. */
typedef struct { uint16_t dac_div,dac_period,adc_div,adc_period,points,blocks; } Rate;
static const Rate rates[] = {
    {60,60,1440,5,400,1}, {30,100,40,150,400,1},
    {10,36,144,5,400,1}, {9,8,9,8,200,5}, {4,10,6,6,36,21}
};
enum { OFF, AC, DC, FAULT, WAVE, NONE=3 };
static MeterPlan plan;
static volatile uint8_t run_state;
static uint16_t lut[400];
/* HT/TC delivers 400 samples or a 50-sample slice in slow quiet mode.
   ISR, pending publication and consumer each have their own frame. */
typedef LabFrame Frame;
// The DC path does not use AC DMA. Share both the AC frames and their
// ping-pong buffer with Trend. The start of the union is also the Scope ring.
static union {
    struct {Frame lcr[3]; union {_Alignas(4) uint16_t input[2][400]; uint16_t dense[960];};} ac;
    TrendTrace history[TRACE_WINDOWS];
    struct {uint16_t dma[WAVE_RING],copy[2*WAVE_N],held[WAVE_N];} scan;
} workspace __asm__("frames");
#define frames workspace.ac.lcr
#define ac_ring workspace.ac.input
// Guarded 100/120/1000 Hz only. Run continuously at 1.92/1.92/2.4 MS/s. Decimate
// to exactly the original timer edges; neither timer is retimed in an IRQ.
static const uint8_t stride[3]={96,80,12};
_Static_assert(96*75==7200 && 80*75==6000 && 12*60==720,"ADC phases");
static _Alignas(4) uint16_t logical[400];
static AcCapture evidence[3]; // ownership follows the triple buffer
static AcState detector;
static unsigned logical_n;
_Static_assert(sizeof workspace <= 16*1024,"shared capture RAM budget");
TrendTrace *hal_trend_memory(void){return workspace.history;}
static bool wave_wrapped;
static volatile uint8_t ready,reader;
static uint8_t writer,channel,blocks;
// Pairs of U/I between probes. Count real pairs, independently of USB.
static const uint8_t cadence[5]={1,1,5,10,16};
static uint8_t interval,remaining;
static bool bad;
static volatile uint32_t dropped,sequence;
static uint32_t dc_sum,ref_sum;
static unsigned dc_n;
static bool dc_ref;
static volatile uint8_t guard_latch;
// Indexed by the actual acquisition plan (including AUTO / VL changes).
// Columns follow MeterPlan.level: 1.0, 0.6, 0.3 and 0.1 V.
static const uint16_t limits[5][4]={
    {1700,1200,600,600}, // 100 Hz
    {1700,1200,600,600}, // 120 Hz
    {1000, 700,600,600}, // 1 kHz
    {1000, 700,600,600}, // 10 kHz
    {1200, 850,600,600}  // 100 kHz
};
// Zero disables every EXT VOLT decision, including the absolute cutoff.
static uint16_t guard_mv,guard_ref16;
static GuardTrace guard_trace;
// Volatile counters in SRAM for post-trip inspection, no flash writes.
static volatile uint32_t ac_warnings,ac_trips;
#define IRQ11 BIT(11)

static inline void copy_block(uint16_t *dst,const uint16_t *src);
#include "quiet.inc"
#include "advisory.inc"
#include "trip_release.inc"

// Retain the SCP03 diagnostics. LIMIT is latched instead of drawing a second badge.
static volatile GuardSample guard_stats;
void hal_guard_set(bool enabled){
    detector.valid=0;
    guard_mv=enabled ? limits[plan.fi][plan.level] : 0;
    guard_ref16=0;
    warning_clear();
}
unsigned hal_guard_status(void){return guard_latch;}
const GuardTrace *hal_guard_trace(void){
    return guard_latch==DC_TRIP && guard_trace.mv ? &guard_trace : NULL;
}
void hal_guard_ack(void){
    if(run_state==OFF){hal_guard_set(0);guard_latch=DC_OK;guard_trace.mv=0;}
}

// Before starting the sine, read PA2 (local midrail, never the DUT).
// One preempted conversion uses PSN4. Discard the first after switching.
// Retain the sum to avoid rounding to a whole ADC step (~17 mV at J1).
static bool sense_reference(uint16_t *ref16){
    ADC(0x10)|=7u<<6;
    ADC(0x38)=2u<<15;
    unsigned sum=0;
    for(unsigned i=0;i<17;i++){
        ADC(0)=0;
        ADC(8)|=BIT(22);
        if(!wait_reg(&ADC(0),4,4,100000))return false;
        unsigned value=ADC(0x3c)&4095u;
        if(i)sum+=value;
    }
    ADC(0)=0;
    ADC(0x38)=0;
    if(sum<16u*1024 || sum>16u*3072)return false;
    *ref16=sum;
    return true;
}

// DC is the signed mean of the existing J1 trip aperture minus PA2.
static unsigned guard_n(void){return plan.fi==3 ? 200 : QUIET_LEN;}
static int32_t guard_delta(const uint16_t *samples){
    unsigned n=guard_n();
    const uint16_t *p=samples+(plan.fi<3 ? QUIET_BEGIN : 400-n);
    int32_t sum=0;
    for(unsigned i=0;i<n;++i)sum+=p[i];
    return 16*sum-(int32_t)guard_ref16*(int32_t)n;
}
static unsigned guard_numerator(int32_t delta){
    return (unsigned)(delta<0?-delta:delta)*55u;
}
static unsigned guard_scale(void){return 52u*guard_n();}

uint32_t hal_misses(void) { return dropped; }

static bool needs_j1(void) {
    // All diode pulses and the D continuity sine use CH0 to detect
    // contact changes. Ordinary LCR sine measurements are pairs.
    return plan.wave!=M_SINE || plan.side==M_AC_J1;
}

static bool pga(unsigned word) {
    pin(PB,6,0);
    bool ok=wait_reg(&SPI3(8),2,2,512);
    if (ok) {
        SPI3(12)=word;
        ok=wait_reg(&SPI3(8),0x82,2,512);
    }
    pin(PB,6,1);
    return ok;
}
static unsigned gain(unsigned actual) {
    return 0x2a01u + ((__builtin_ctz(actual))<<4);
}
static bool good_gain(unsigned v,unsigned max) {
    return v && v<=max && !(v&(v-1));
}

static bool adc_on(bool dc) {
    CRM(0x24)|=BIT(8);
    CRM(0x24)&=~BIT(8);
    ADC(0x304)=dc ? 0x20000 : 0; // 36/72 MHz
    ADC(0xd0)=9;                 // XTEST before ADCEN
    ADC(0x10)=dc ? 0x1ff : 7;   // PA0 always 640.5 cycles
    ADC(0x34)=dc ? 2 : 1;
    ADC(0x38)=0;                 // preempted PA0
    ADC(8)=1;
    if (!wait_reg(&ADC(0),64,64,100000)) return false;
    ADC(8)|=8;
    if (!wait_reg(&ADC(8),8,0,100000)) return false;
    ADC(8)|=4;
    return wait_reg(&ADC(8),4,0,100000) && wait_reg(&ADC(0),64,64,100000);
}

static void stop_clocks(void) {
    TMR1(0)=0;
    TMR2(0)=0;
    ADC(8)=0;
    DAC(0)=0;
    DMA(8)=0;
    DMA(0x1c)=0;
    DMA(4)=0xff;
    DAC(0x34)=BIT(13);
}

void hal_stop(void) {
    R32(0xe000e180u)=IRQ11;
    __asm volatile("dsb\n isb" ::: "memory");
    warning_clear();
    stop_clocks();
    R32(0xe000e280u)=IRQ11;
    run_state=OFF;
    scope_restart();
    ready=reader=NONE;
    pin(PC,15,0);
    pin(PC,14,1);
    gpio(PB,0,INPUT,FLOATING,0);
    gpio(PB,2,INPUT,FLOATING,0);
}

#include "wave.inc"

static bool start_dc(bool reuse_ref) {
    if (!pga(0x2a00) || !adc_on(true)) return false;
    // 256 conversions, shift 4: a 12-bit sample has 16 counts/LSB.
    ADC(0x80)=0x9d;
    ADC(4)=0x100;
    ADC(8)=0x07000401;
    dc_ref=!reuse_ref;
    if (reuse_ref) ADC(0x34)=1;
    else ref_sum=0;
    dc_sum=dc_n=0;
    run_state=DC;
    ADC(8)|=BIT(30);
    return true;
}

static bool dc_read(HalSample *s) {
    if (!(ADC(0)&2)) return false;
    unsigned value=ADC(0x4c)&0xffff;
    bool complete=false;
    if (!dc_ref && dc_n) scope_dc(value,ref_sum,sequence+1,&plan);
    if (dc_ref) {
        ref_sum+=value;
        if (++dc_n==20) {
            dc_ref=false;
            dc_n=0;
            ADC(0x34)=1;
        }
    } else if(plan.side==M_DC_EVENT){
        // Skip the first conversion after switching to PA1. Each subsequent
        // hardware result already integrates 256 ADC samples. Timestamp it
        // separately so short excursions do not disappear into a V average.
        if(dc_n){
            float volts=(20.f*value-(float)ref_sum)*(21.f*3.3f/(20.f*16.f*4095.f));
            *s=(HalSample){.volts=volts,.seq=++sequence};
            complete=true;
        }
        dc_n=1;
    } else {
        if (dc_n) dc_sum+=value; // discard first sample of every group
        if (++dc_n==11) {
            float volts=((float)dc_sum*2.f-(float)ref_sum)*(21.f*3.3f/(20.f*16.f*4095.f));
            *s=(HalSample){.volts=volts,.seq=++sequence};
            dc_n=dc_sum=0;
            complete=true;
        }
    }
    ADC(8)|=BIT(30);
    return complete;
}

static bool start_ac(void) {
    const Rate *r=&rates[plan.fi];
    bool wide=J1_LAB==2 && plan.side==LAB_LCR && guard_mv && plan.wave==M_SINE && plan.fi<3;
    logical_n=0;
    pin(PB,0,0); pin(PB,2,0);
    gpio(PB,0,plan.fi<4 ? OUT : INPUT,plan.fi<4 ? DOWN : FLOATING,0);
    gpio(PB,2,plan.fi<2 ? OUT : INPUT,plan.fi<2 ? DOWN : FLOATING,0);
    pin(PC,14,plan.ref==10000);
    if (!pga(gain(plan.gu)) || !adc_on(false)) return false;
    if(plan.side==LAB_LCR && guard_mv && !guard_ref16 && !sense_reference(&guard_ref16)){
        stop_clocks();
        guard_latch=DC_REF_ERROR;
        return false;
    }
    meter_dac(&plan,lut);

    TMR1(0x28)=wide ? (plan.fi==2 ? 11:14) : r->adc_div-1;
    TMR1(0x2c)=wide ? 4 : r->adc_period-1;
    TMR1(0x14)=1;
    TMR1(4)=0x20;
    TMR2(0x28)=r->dac_div-1;
    TMR2(0x2c)=r->dac_period-1;
    TMR2(0x14)=1;
    TMR2(4)=0x20;

    DMA(0x100)=1;
    DMA(0x104)=5;
    DMA(0x108)=6;
    DMA(0x0c)=800;
    DMA(0x10)=0x4001204c;
    DMA(0x14)=(uintptr_t)ac_ring;
    quiet_start(r);
    if(wide)DMA(0x0c)=2*(plan.fi<2 ? 5:25)*stride[plan.fi];
    DMA(0x24)=0x40007408;
    DMA(4)=0xff;
    DMA(8)=0x25af; // AC input: circular 16-bit, HT + TC + error
    DMA(0x1c)=0x15b1; // DAC: circular 16-bit
    DAC(8)=lut[r->points-1]; // preload the first update
    DAC(0)=0x1025;
    ADC(8)=0x10000301;
    writer=channel=blocks=0;
    interval=plan.side==LAB_LCR ? cadence[plan.fi] : 0;
    remaining=1; // prime with one U/I pair after every plan or battery restart
    frames[0].marked=0;
    bad=false;
    run_state=AC;
    *(volatile uint8_t *)0xe000e40bu=0x20;
    R32(0xe000e280u)=IRQ11;
    R32(0xe000e100u)=IRQ11;
    // Keep the relative start phase independent of SysTick and USB.
    uint32_t pm=mask_irq();
    TMR2(0)=1;
    TMR1(0)=1;
    unmask_irq(pm);
    return true;
}

bool hal_plan(const MeterPlan *p) {
    if(guard_latch)return false;
    if (p && (run_state==AC || run_state==DC) && !memcmp(&plan,p,sizeof plan)) return true;
    hal_stop();
    if(guard_latch)return false;
    if (!p || p->wave>M_DC || p->fi>4 || p->level>3) return false;
    unsigned max=p->fi>=3 ? 32 : 128;
    if (!good_gain(p->gu,max) || !good_gain(p->gi,max) ||
        (p->ref!=100 && p->ref!=10000)) return false;
    if (p->wave==M_SINE && p->side==M_AC_J1 && p->fi!=2) return false;
    if (p->side==LAB_LCR && p->wave!=M_SINE) return false;
    if (p->wave!=M_SINE && p->wave!=M_DC &&
        (p->fi!=2 || p->gu!=1 || p->gi!=8 || p->ref!=100)) return false;
    plan=*p;
    if(guard_mv)guard_mv=limits[p->fi][p->level];
    if (plan.wave==M_DC ? start_dc(false) : start_ac()) return true;
    hal_stop();
    ++dropped;
    return false;
}

/* Require a fresh transition, not a single read of residue 18.
   A failed synchronization invalidates both sides of that edge. */
static bool sync_edge(bool to_i) {
    volatile uint32_t *port=&R32(PC+(to_i ? 0x18 : 0x28));
    volatile uint32_t *cnt=&DMA(0x20);
    uint32_t left=320,slot,target=18;
    if(quiet.on){
        // The circular DAC now contains twenty 36-sample periods.
        // Lock to the next 19 -> 18 transition in the active period.
        unsigned count=*cnt;
        target+=36u*((count+720u-19u)/36u%20u);
    }
    __asm volatile(
        "1: ldr %[s],[%[c]]\n"
        "cmp %[s],%[before]\nbeq 2f\n"
        "subs %[n],#1\nbne 1b\nb 3f\n"
        "2: ldr %[s],[%[c]]\n"
        "cmp %[s],%[target]\nbeq 3f\n"
        "subs %[n],#1\nbne 2b\n"
        "3: str %[v],[%[p]]\ndsb\nldr %[s],[%[c]]\n"
        : [s]"=&r"(slot), [n]"+&r"(left)
        : [before]"r"(target+1), [target]"r"(target), [c]"r"(cnt), [p]"r"(port), [v]"r"(0x8000u) : "memory","cc");
    return left && (slot==target || slot+1==target);
}

/* Both endpoints are aligned. Fixed bursts avoid the byte-at-a-time
   Thumb memcpy emitted by -Os for an 800-byte transfer. */
static inline void copy_block(uint16_t *dst,const uint16_t *src) {
    unsigned n=sizeof ac_ring[0]/16;
    __asm volatile(
        "1: ldmia %[src]!,{r0-r3}\n"
        "stmia %[dst]!,{r0-r3}\n"
        "subs %[n],#1\nbne 1b"
        : [dst]"+&r"(dst), [src]"+&r"(src), [n]"+&r"(n)
        : : "r0","r1","r2","r3","cc","memory");
}

static void failed(void) {
    warning_clear();
    stop_clocks();
    run_state=FAULT;
    ready=NONE;
    ++dropped;
}

// ABS stops after J1 alone. For the other decisions the matching pair
// is already complete and stays in the stopped ADC workspace until MENU.
static __attribute__((noinline)) void guard_trip(const uint16_t *samples,int32_t delta,unsigned mv,int peak16,unsigned flags,const Frame *pair){
    stop_clocks();
    ready=NONE;
    run_state=OFF;
    warning_clear();
    unsigned n=plan.fi==4 ? 40 : 200;
    unsigned len=plan.fi<3 ? QUIET_PRE : n;
    const uint16_t *pre=samples+(plan.fi<3 ? QUIET_BEGIN-QUIET_PRE : 400-2*n);
    int32_t sum=0;
    for(unsigned k=0;k<len;k++)sum+=pre[k];
    guard_trace.previous=16*sum*(int32_t)(n/len)-(int32_t)guard_ref16*(int32_t)n;
    guard_trace.delta=delta*(int32_t)(n/guard_n());
    guard_trace.mv=mv;
    guard_trace.ref16=guard_ref16;
    guard_trace.fi=plan.fi;
    guard_trace.level=plan.level;
    guard_trace.ac_peak16=peak16;
    guard_trace.ac_flags=flags;
    guard_trace.shunt=plan.ref;
    guard_trace.gu=plan.gu;
    guard_trace.gi=plan.gi;
    if(peak16)++ac_trips;
    guard_trace.stamp=ticks;
    guard_trace.ac_warnings=ac_warnings;
    guard_trace.ac_trips=ac_trips;
    guard_trace.j1=samples;
    guard_trace.pair=pair;
    __asm volatile("dmb" ::: "memory");
    guard_latch=DC_TRIP;
}

// Strict > 2500 mV on either polarity. Never round to display mV first.
// Only in guarded quiet slots. A previous OPEN pair cannot inhibit this trip.
static __attribute__((noinline)) bool guard_absolute(const uint16_t *samples){
    int32_t delta=guard_delta(samples);
    if(guard_numerator(delta)<=DC_ABSOLUTE_MV*guard_scale())return false;
    guard_trip(samples,delta,DC_ABSOLUTE_MV,0,0,NULL);
    return true;
}

// Only a subsequent pair from the same DMA writer may suppress a 1X.
static __attribute__((noinline)) bool guard_after_pair(Frame *f){
    const uint16_t *samples=f->data[2];
    int32_t delta=guard_delta(samples);
    bool opening=opening_pair(f);
    ++guard_stats.windows;
    guard_stats.limit_mv=guard_mv;
    guard_stats.flags=opening ? 1u : 0u;
    if(!opening && guard_numerator(delta)>=guard_mv*guard_scale()){
        guard_trip(samples,delta,guard_mv,0,0,f);
        return false;
    }
    f->guard=guard_stats;
    advisory_queue(samples,opening);
    return true;
}

#include "ac_guard.inc"

// 5 logical ticks per IRQ at 100/120 Hz, 25 at 1 kHz. Only the last
// 40 ticks of the sixth logical slice belong to the quiet aperture.
static inline void decimate(unsigned half,unsigned count){
    unsigned step=stride[plan.fi];
    const uint16_t *src=workspace.ac.dense+half*count*step;
    unsigned end=logical_n+count;
    if(channel==2 && end>QUIET_BEGIN && end<=QUIET_BEGIN+QUIET_LEN){
        AcCapture *a=evidence+writer;
        unsigned begin=logical_n<QUIET_BEGIN ? QUIET_BEGIN : logical_n;
        const uint16_t *p=src+(begin-logical_n)*step;
        unsigned num=(end-begin)*step;
        if(begin==QUIET_BEGIN)a->burst=(AcMom){0};
        ac_accumulate(&a->burst,p,num);
        unsigned total=QUIET_LEN*step;
        unsigned start=total>400 ? total-400 : 0;
        unsigned first=(begin-QUIET_BEGIN)*step;
        unsigned skip=first<start ? start-first : 0;
        if(num>skip)memcpy(a->fast+(first+skip-start),p+skip,(num-skip)*2);
    }
    for(unsigned i=0;i<count;i++)logical[logical_n+i]=src[(i+1)*step-1];
    logical_n=end;
}

void DMA1_Channel1_IRQHandler(void) {
    unsigned flags=DMA(0);
    DMA(4)=15;
    if (run_state!=AC) return;
    if ((flags&0x88) || (flags&6)==6 || (DAC(0x34)&BIT(13)) || (ADC(0)&32)) {
        failed();
        return;
    }
    if (!(flags&6)) return;
    unsigned half=(flags&2) ? 1 : 0;
    bool wide=quiet.on && plan.fi<3;
    if(wide){
        unsigned count=plan.fi<2 ? 5 : 25;
        if(half!=((logical_n/count)&1u)){failed();return;}
        decimate(half,count);
        __asm volatile("dmb" ::: "memory");
        if(DMA(0)&14){failed();return;}
        if(logical_n%SLICE)return;
        unsigned part=logical_n/SLICE;
        slow_schedule(part);
        if(part<400/SLICE){
            __asm volatile("dmb" ::: "memory");
            if(DMA(0)&14){failed();return;}
            if(channel==2 && part*SLICE==QUIET_BEGIN+QUIET_LEN)
                guard_absolute(logical);
            return;
        }
        logical_n=0;
    }
    if (++blocks<rates[plan.fi].blocks) {
        if(quiet.on && channel==1 && remaining==1 && blocks+1==rates[plan.fi].blocks)
            fast_schedule(half,blocks); // pre-arm first flat bank during I
        if(quiet.on && channel==2){
            if(blocks==quiet.sample_block){
                copy_block(frames[writer].data[2],ac_ring[half]);
                __asm volatile("dmb" ::: "memory");
                if(DMA(0)&14){failed();return;}
                if(guard_absolute(frames[writer].data[2]))return;
            }
            fast_schedule(half,blocks);
            if(DMA(0)&14){failed();return;}
        }
        // At 10/100 kHz preserve the very first 400 samples as well as
        // the final block. Never use the extra early copy for metrology.
        if(interval && blocks==1){
            copy_block(frames[writer].edge[channel],ac_ring[half]);
            __asm volatile("dmb" ::: "memory");
            if(DMA(0)&14)failed();
        }
        return;
    }
    blocks=0;
    // A diode publishes on J1. A lab pair publishes on I, even when
    // the following slot is J1. That slot belongs to the NEXT pair.
    bool diode=needs_j1();
    bool finish=channel==(diode ? 2 : 1);
    bool mark=interval && channel==1 && --remaining==0;
    if(mark)remaining=interval;
    unsigned next=channel==0 ? 1 : channel==1 && (diode || (J1_LAB==2 && mark)) ? 2 : 0;
    bool ok=true;
    // The J1 pause starts on CH0 x1 in the U configuration. Keep the
    // unguarded and diode switch sequences exactly as before.
    bool to_i=next==1 || (next==2 && !quiet.on);
    if (plan.fi==4) ok=sync_edge(to_i);
    else if (next!=2 || quiet.on) pin(PC,15,to_i);
    unsigned word=next==2 ? (diode ? 0x2a40 : 0x2a00) : gain(next ? plan.gi : plan.gu);
    if (!pga(word)) { failed(); return; }
    // DMA is now filling the opposite half. Never publish a torn block.
    // Quiet J1 was already captured before the high-rate recovery blocks.
    if(!(quiet.on && channel==2 && plan.fi>=3))
        copy_block(frames[writer].data[channel],wide ? logical : ac_ring[half]);
    __asm volatile("dmb" ::: "memory");
    if (DMA(0)&14) { failed(); return; }
    if(quiet.on && next==2 && plan.fi>=3)fast_schedule(half,0);
    if(quiet.on && channel==1 && frames[writer].marked){
        // A broken frame cannot supply a valid U/I verdict.
        if(!ok || bad)warning_clear();
        else if(!guard_after_pair(&frames[writer]))return;
    }
    if (DMA(0)&14) { failed(); return; }
    if (!ok) { ++dropped; bad=true; }
    channel=next;
    if (!finish) return;
    if (!bad) {
        if (ready!=NONE) ++dropped;
        frames[writer].interval=interval;
        ++sequence;
        ready=writer;
        do { if (++writer==3) writer=0; } while (writer==reader);
    }
    // Set on the I -> J1 transition only. The new writer stays private
    // through J1 and U until the immediately following I is complete.
    frames[writer].marked=mark;
    bad=!ok;
}

bool hal_read(HalSample *s) {
    if (!s) return false;
    if (run_state==FAULT) {
        hal_plan(&plan); // start again from U, discard any partial pair
        return false;
    }
    if (run_state==DC) return dc_read(s);
    if (run_state!=AC || ready==NONE) return false;
    uint32_t pm=mask_irq();
    unsigned idx=ready;
    uint32_t seq=sequence;
    if (idx!=NONE) reader=idx;
    ready=NONE;
    unmask_irq(pm);
    if (idx==NONE) return false;
    Frame *f=&frames[idx];
    f->capture=NULL;
    if(quiet.on && f->marked){
        AcCapture *ac=evidence+idx;
        bool low=plan.fi<3;
        uint32_t epoch=mail.epoch,stamp=mail.at;
        if(epoch!=ac_epoch || (uint16_t)(f->guard.windows-ac_window)!=1){
            detector.valid=0;
            ac_watch=(AcWatch){0};
        }
        ac_epoch=epoch;
        ac_window=f->guard.windows;
        AcInput input={
            f->data[0],f->data[1],f->data[2]+(low?QUIET_BEGIN:0),
            low?&ac->burst:NULL,low?QUIET_LEN:400,guard_ref16,plan.fi,plan.level,
            plan.gu,plan.gi,plan.ref,f->guard.flags&1u,stamp
        };
        ac_observe(&input,&detector,&ac->result);
        if(!guard_ac_complete(f,ac,epoch,stamp))return false;
        f->capture=ac;
        f->guard.flags=(f->guard.flags&3u)|((ac->result.flags&127u)<<2);
    }
    *s=(HalSample){.u=f->data[0],.i=f->data[1],
                   .j1=needs_j1() ? f->data[2] : NULL,.seq=seq};
    const Rate *r=&rates[plan.fi];
    if(!f->interval || f->marked)
        scope_ac(&plan,s,lut,r->points,r->adc_div*r->adc_period,
                 r->dac_div*r->dac_period,r->blocks,f->interval ? f : NULL,
                 quiet.on ? (0x55000000u | (uint32_t)(hal_guard_warning()!=0)<<23 |
                             (uint32_t)quiet.sample_block<<16 | guard_ref16) : 0);
    return true;
}

uint16_t hal_battery_mv(void) {
    /* Running a preempted conversion in the middle of continuous ADC
       sampling loses trigger slots and shifts the phase. Discard the
       partial frame and restart both timers together after the poll. */
    // Passive Scope restarts from wave_poll with a fresh PA2 reference.
    // Never replay an old LCR plan (or start the DAC) after Scope.
    bool resume=run_state!=OFF && run_state!=WAVE;
    bool reuse_ref=run_state==DC && plan.side==M_DC_EVENT && !dc_ref;
    hal_stop();
    guard_ref16=0;
    warning_clear();
    uint16_t mv=0;
    if (adc_on(false)) {
        ADC(0)=0;
        ADC(8)|=BIT(22);
        if (wait_reg(&ADC(0),4,4,100000))
            mv=(uint16_t)(((ADC(0x3c)&4095u)*6600u +2048u)/4096u);
    }
    ADC(8)=0;
    if(reuse_ref){
        // Do not lose 20 reference conversions on every battery check in
        // WATCH / TIMER. A new measurement session always takes a fresh ref.
        if(!start_dc(true))failed();
    }else if (resume) hal_plan(&plan);
    return mv;
}
