/* VlasovLab ST2. All state belongs to a single foreground consumer. */
#include "meter.h"
#include <math.h>
#include <stddef.h>
#include <string.h>
#include <stdbool.h>

typedef uint16_t u16;
const uint32_t meter_hz[5]={100,120,1000,10000,100000};
static const float nodes[]={0,1,10,100,1000,10000,100000,1000000,10000000,20000000};
static const MeterCal *cal;
_Static_assert(sizeof(MeterCal)==968,"ST2 calibration layout");

static int valid(const MeterCal *p){
    if(!(p->dc>=.5f && p->dc<=1.5f))return 0;
    for(unsigned k=0;k<20;k++){
        const float *z=p->z[k];
        if(!(z[0]>=0 && z[0]<.5f && fabsf(p->c_uF[k])<1.f &&
             fabsf(p->l_mH[k])<1.f))return 0;
        for(unsigned j=1;j<=8;j++)
            if(!(z[j]>z[j-1] && z[j]<nodes[j]*4.f))return 0;
        /* OPEN can fall below the 10 MOhm reading on a real table. */
        if(!(z[9]>100000 && z[9]<1e10f))return 0;
    }
    return 1;
}

unsigned meter_calibration(const void *table){
    const MeterCal *a=(const MeterCal*)0x08006000, *b=(const MeterCal*)0x08005800;
    if(table && valid(table)){cal=table;return 3;}
    if(valid(a)){cal=a;return 1;}
    if(valid(b)){cal=b;return 2;}
    cal=NULL;
    return 0;
}
const MeterCal *meter_table(void){return cal;}
float meter_open_ceiling(unsigned fi,unsigned level){
    float z=cal ? .98f*cal->z[level*5+fi][9] : 1e7f;
    return z>0 && z<1e7f ? z : 1e7f;
}

typedef struct {float sum,lo,hi;} Trim;
typedef struct {float prev,older,a,b;} Channel;
typedef struct {
    uint32_t start,last;
    unsigned count,key;
    Channel c[15];
} Filter;
typedef struct {
    MeterPlan p;
    MeterResult out;
    unsigned mode,method,speed;
    unsigned skip,range_count,overload,ac_age,settle,busy;
    uint32_t last;
    unsigned count;
    Trim magnitude,angle;
    Trim conductance,susceptance;
    bool high_r,high_contact,fixed,raw_iq,manual,sweep;
    float re,im;
    Filter filter;
    MeterWindow window;
} Meter;
static Meter m;
static uint32_t recoveries;
MeterWindow meter_window(void){return m.window;}
uint32_t meter_recoveries(void){return recoveries;}
const MeterPlan *meter_plan(void){return &m.p;}

/* Drive range 0 is full width-limited output, 1 TRACK, 2 SBD. */
enum { FULL31=2047, NARROW31=1, WIDE31=2 };
static struct {
    const u16 *u,*i,*j;
    uint32_t tick,iv_time;
    u16 start_ms,diode_result;
    uint8_t npairs,tone,valid,pol,projected;
    float iv_mean;
    struct {
        unsigned since,lockAt,recent;
        u16 amp,request,lower,upper,anchorI,anchorV,alt,hi8,lo8;
        uint8_t streak,fast,consecutive,retry,bad,pick,near;
    } servo;
    struct {u16 i,j,high,low,locked;uint8_t above,pending;} point;
    struct {u16 ir30,vr30;uint8_t side30,pad,range30;} v;
} d;
#define S31 d.servo
#define RANGE30 d.v.range30
#define AMP31 (RANGE30 ? S31.amp : FULL31)
#define PROBE26 (m.p.wave==M_PROBE)
#define TICKS d.tick
#define U d.u
#define I d.i
#define J20 d.j
#include "vf_fit.inc"
#include "diode.inc"
#undef U
#undef I
#undef J20

void meter_dac(const MeterPlan *p,uint16_t out[400]){
    if(p->wave==M_DC)return;
    if(p->wave==M_SINE){
        /* 1.5.5 DAC tables: p-p scale before the AFE, then offset in LSB. */
        static const float peak[2][4]={{3.1f,1.9f,.9f,.3f},{2.9f,1.7f,.9f,.3f}};
        static const u16 offset[2][5]={{1675,124,124,1024,372},{1514,1427,1390,1390,1365}};
        unsigned n=p->fi==4?36:p->fi==3?200:400;
        float a=peak[p->fi>=2][p->level]*2048.f;
        unsigned b=p->level>=2?offset[p->level-2][p->fi]:0;
        for(unsigned k=0;k<n;k++){
            float s=sinf(6.283184f*k/n);
            unsigned v=(unsigned)((1.f+s)*a/3.3f+.5f)+b;
            out[k]=v>4095?4095:v;
        }
        return;
    }
    static const u16 edge[]={1800,1800,1628,1178,622,172};
    unsigned amp=p->amp>FULL31?FULL31:p->amp;
    for(unsigned k=0;k<200;k++){
        unsigned t=k<100?100-k:k-100;
        if(p->wave==M_WIDE)t=t<=12?0:t-11;
        unsigned v=p->wave==M_PROBE?(t<3?120*(3-t):0):
                   t<6?(edge[t]*amp+900)/1800:0;
        out[k]=2048+v;
        out[k+200]=2048-v;
    }
}

static void pulse(unsigned req,int probe){
    vf_reset();
    RANGE30=probe || req==FULL31?0:(req&WIDE_REQUEST)?WIDE31:NARROW31;
    S31.amp=req&4095;
    if(!RANGE30){
        S31.amp=FULL31;
        S31.upper=FULL31+1;
        S31.lower=0;
        if(probe)S31.retry=0;
    }
    if(!RANGE30 || ((S31.recent>>12)&15)!=RANGE30)S31.recent=0;
    S31.bad=S31.pick=S31.near=S31.request=S31.consecutive=S31.streak=0;
    S31.since=TICKS;
    d.v.pad=d.v.ir30=d.v.vr30=0;
    d.npairs=d.point.i=d.point.locked=0;
    d.diode_result=0;
    m.skip=RANGE30?2:1;
    unsigned wave=probe?M_PROBE:RANGE30==WIDE31?M_WIDE:M_NARROW;
    m.p=(MeterPlan){2,0,1,8,wave,d.v.side30,100,AMP31};
}
static void reset_group(void){
    m.count=0;m.re=m.im=0;
}
static void reset_filter(void){
    reset_group();
    m.high_contact=false;
    m.filter.count=m.busy=0;
}
static void diode_start(void){
    reset_filter();
    memset(&d,0,sizeof d);
    pulse(FULL31,0);
}

void meter_start(unsigned mode,unsigned fi,unsigned level,unsigned method,unsigned speed){
    memset(&m,0,sizeof m);
    m.mode=mode<=M_V?mode:M_AUTO;
    m.method=(mode==M_L && method==M_VLASOV && vl_supported(fi,level)) ? M_VLASOV : M_FNIRSI;
    m.speed=speed<=M_PRECISION?speed:M_ADAPTIVE;
    m.p=(MeterPlan){fi<5?fi:2,level<4?level:1,1,1,M_SINE,0,100,0};
    m.skip=1;
    if(m.method==M_VLASOV){
        m.p=(MeterPlan){VL_FI,VL_LEVEL,VL_U,VL_I,M_SINE,0,VL_REF,0};
    }else if(m.mode==M_D)diode_start();
    else if(m.mode==M_V)m.p.wave=M_DC;
    else if(m.mode==M_L && m.p.fi==4)m.p.gu=32;
}

void meter_enable_manual(void){
    m.manual=true;
    m.high_r=m.mode==M_R && m.p.fi<4 && m.p.level<=1;
}
void meter_enable_sweep(void){m.sweep=true;}

/* The remote parser validates gains and operating point before restart.
 * With fixed gains the live plan remains immutable even on overload. */
void meter_fixed_iq(unsigned gu,unsigned gi,int fitted){
    m.method=M_VLASOV;
    m.fixed=true;
    m.raw_iq=!fitted;
    m.p.gu=gu;
    m.p.gi=gi;
    m.p.ref=VL_REF;
    m.skip=2;
}

static const MeterResult *diode(const u16 *u,const u16 *i,const u16 *j1,uint32_t ms){
    d.u=u;d.i=i;d.j=j1;d.tick=ms;
    measure20();
    unsigned q=d.diode_result,state=q>>12;
    MeterResult *r=&m.out;
    *r=(MeterResult){.mode=M_D,.status=M_BUSY};
    if(RANGE30==WIDE31)r->flags|=M_SBD;
    if(state==D_SHORT){
        if(!PROBE26)pulse(FULL31,1);
        else if(++d.v.pad>=8){
            /* Confirmed short: a 1 kHz AC impedance check owns the tone. */
            m.p=(MeterPlan){2,1,16,1,M_SINE,M_AC_J1,100,0};
            m.skip=2;
            m.ac_age=0;
            reset_filter();
        }
        d.valid=0;
        if(d.tone)r->flags|=M_BEEP;
    }else if(PROBE26){
        pulse(FULL31,0);
    }else if(q&2047){
        unsigned trim=trim32(q);
        r->status=state==CROSS31 && d.point.above==RECOVERED33?M_MEM:M_OK;
        r->reverse=(q>>11)&1;
        r->uncal=(q&2047)*.001f;
        r->value=r->raw=((q&2047)-trim)*.001f;
        r->ifwd=(state==CROSS31?(S31.pick==USE800?800:1000):ua27(d.point.i))*1e-6f;
        /* A selected 800 uA crossing already required a valid 1 mA bracket.
           Only flag a measured crest below the lower edge of the servo band. */
        r->if_shortfall=state!=CROSS31 && d.point.i<GOAL31-BAND31;
        /* Never delay an indication or change the DAC to build a fit.
           Preserve the real IF, raw and uncal. Only the displayed Vf
           and its tagged result in ST2B refer to the 1 mA projection. */
        if(r->if_shortfall && !RANGE30 && state==D_VF && vf.peak>=VF_MIN_PEAK_UA){
            unsigned mv=vf_fit();
            if(mv){
                r->projected=1;
                r->flags|=M_EST;
                r->value=(mv-trim_1ma(mv))*.001f;
            }
        }
        if(RANGE30==WIDE31 && d.v.ir30){
            r->irev=d.v.ir30*1e-6f;
            r->vrev=d.v.vr30*.001f;
        }
        if(trim)r->flags|=M_EST;
        if(!r->projected && (state==D_WEAK || (r->if_shortfall && d.point.i<I800)))r->flags|=M_LOW;
        if(!d.valid || d.pol!=r->reverse || d.projected!=r->projected)r->flags|=M_NEW;
        d.projected=r->projected;
        d.valid=1;d.pol=r->reverse;
    }else if(state==D_OL || state==D_LIMIT){
        d.valid=0;
        r->status=state==D_OL?M_OPEN:M_LIMIT;
    }else{
        unsigned adj=held33();
        if(adj){
            r->value=(adj&2047)*.001f;
            r->reverse=adj>>11;
            r->status=M_ADJ;
        }
    }
    if(S31.request)pulse(S31.request,0);
    return r;
}

#include "filter.inc"
#include "lcr.inc"
