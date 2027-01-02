/* LCR and automatic continuity, no shared ISR state. */
static float length(float r,float x){return sqrtf(r*r+x*x);}
static void collect(Trim *t,float x){
    if(!m.count)*t=(Trim){x,x,x};
    else{
        t->sum+=x;
        if(x<t->lo)t->lo=x;
        if(x>t->hi)t->hi=x;
    }
}
static float trimmed(const Trim *t){
    return (t->sum-t->hi-t->lo)/(m.count-2);
}
typedef struct {unsigned lo,hi;} Span;
static Span span(const u16 *p,unsigned k,unsigned end){
    Span s={4095,0};
    for(;k<end;k++){
        if(p[k]<s.lo)s.lo=p[k];
        if(p[k]>s.hi)s.hi=p[k];
    }
    return s;
}
static int clipped(Span s){return s.lo<32 || s.hi>4063;}
static void observe(Span u,Span i,uint32_t ms){
    m.window=(MeterWindow){ms,m.p.ref,m.p.gu,m.p.gi,u.lo,u.hi,i.lo,i.hi,
                           m.p.fi,m.p.level,m.mode,clipped(u) | (clipped(i)<<1)};
}

/* D continuity only, 0.6 V sine. The OEM J1 gate clears its Vf register
   below 200 codes of asymmetry about 2045. Above the gate its cubic on
   nonnegative I span has a global minimum 0.210927 V, always > 50 mV.
   The boolean exit can therefore be tested without computing a second
   Vf or waiting ten more triples. No OEM diode value reaches the user. */
static int leave_continuity(const u16 *j1){
    Span j=span(j1,50,250);
    int up=abs31((int)j.hi-2045),down=abs31((int)j.lo-2045);
    return abs31(up-down)>=200;
}

static int above_agc_window(Span s){return s.hi>3750 || s.lo<330;}
static unsigned agc(Span s,unsigned gain,unsigned limit){
    unsigned v=s.hi-s.lo;
    if(above_agc_window(s))return gain>1?gain/2:gain;
    if(v>=1000 || gain==limit)return gain;
    while(gain<limit && v<1450){gain*=2;v*=2;}
    return gain;
}

static int retune(Span u,Span i){
    unsigned max=m.p.fi>=3?32:128;
    unsigned gu=agc(u,m.p.gu,max),gi=agc(i,m.p.gi,max);
    if(gu==m.p.gu && gi==m.p.gi)return 0;
    m.p.gu=gu;m.p.gi=gi;
    m.skip=1;m.range_count=m.overload=0;
    reset_filter();
    return 1;
}
static void set_range(unsigned ref){
    m.p.ref=ref;
    m.p.gu=m.p.gi=1;
    m.skip=1;m.range_count=m.overload=0;
    reset_filter();
}
static int change_range(float z){
    if(m.mode==M_D)return 0;
    if((m.p.ref==100 && z>11000) || (m.p.ref==10000 && z<10000)){
        if(++m.range_count>=3){
            set_range(m.p.ref==100?10000:100);
        }else reset_group();
        return 1;
    }
    m.range_count=0;
    return 0;
}

/* 1.5.5 FFT-free path: one period from sample 50, half-period absolute
   deviations, in-phase and +90-degree displaced correlation. */
static inline __attribute__((always_inline)) float stock_half(const u16 *u,const u16 *i,
        unsigned n,float *phase,unsigned su,unsigned si){
    float mu=(float)su/n,mi=(float)si/n;
    float au=0,ai=0,a=0,b=0;
    for(unsigned k=0;k<n/2;k++){
        float x=u[k]-mu,y=i[k]-mi;
        au+=fabsf(x);ai+=fabsf(y);
        a+=x*y;b+=(u[k+n/4]-mu)*y;
    }
    *phase=(a==0 && b==0)?0:-atan2f(b,a);
    return ai>0?(au*m.p.gi*m.p.ref)/(ai*m.p.gu):1e12f;
}
static float stock(const u16 *u,const u16 *i,unsigned n,float *phase){
    unsigned su=0,si=0;
    u+=50;i+=50;
    for(unsigned k=0;k<n;k++){su+=u[k];si+=i[k];}
    return stock_half(u,i,n,phase,su,si);
}

#include "fundamental.inc"

/* Eight complete periods at 100 kHz. Folding cycles before
   correlation removes the offset exactly and reduces FPU work. */
static int complex_pair(const u16 *u,const u16 *i,float *re,float *im){
    if(m.p.fi!=4)return low_frequency_z(u,i,re,im);
    static const float sn[40]={
        0,.156434465f,.309016994f,.453990500f,.587785252f,.707106781f,.809016994f,.891006524f,.951056516f,.987688341f,
        1,.987688341f,.951056516f,.891006524f,.809016994f,.707106781f,.587785252f,.453990500f,.309016994f,.156434465f,
        0,-.156434465f,-.309016994f,-.453990500f,-.587785252f,-.707106781f,-.809016994f,-.891006524f,-.951056516f,-.987688341f,
        -1,-.987688341f,-.951056516f,-.891006524f,-.809016994f,-.707106781f,-.587785252f,-.453990500f,-.309016994f,-.156434465f
    };
    float ur=0,ui=0,ir=0,ii=0;
    for(unsigned k=0;k<20;k++){
        int su=0,si=0;
        for(unsigned j=40+k;j<360;j+=40){
            su+=u[j]-u[j+20];
            si+=i[j]-i[j+20];
        }
        ur+=su*sn[k+10];ui-=su*sn[k];
        ir+=si*sn[k+10];ii-=si*sn[k];
    }
    float den=ir*ir+ii*ii;
    if(den<(160.f*32)*(160.f*32))return 0;
    float ratio=(float)m.p.ref*m.p.gi/m.p.gu/den;
    *re=(ur*ir+ui*ii)*ratio;
    *im=(ui*ir-ur*ii)*ratio;
    return 1;
}

static float interpolate(float x,float x0,float x1,float y0,float y1){
    return y0+(y1-y0)*((x-x0)/(x1-x0));
}
static float curve(float z,const float *knots){
    static const float val[]={1,2,3,3.9f,5.1f,6.2f,7.5f,8.2f,9.1f,10};
    unsigned k=0;
    while(k<8 && z>knots[k+1])++k;
    return interpolate(z,knots[k],knots[k+1],val[k],val[k+1]);
}

/* The 100 kHz and 0.1 V piecewise corrections are separate functions
   in 1.5.5 (0x080144c0, 0x08014248). The final low-Z polynomial is
   applied to the interpolated magnitude, not to the result in henries. */
static float correction(float z,const float *row,unsigned *interval){
    static const float hf[]={1,2.3f,3.30004f,4.20007f,5.40005f,6.50004f,7.80002f,8.5f,9.20003f,10};
    static const float lv[]={1,2.13f,3.25f,4.23f,5.54f,6.6f,8,8.6f,9.5f,10};
    unsigned k=0;
    while(k<9 && z>row[k+1])++k;
    *interval=k;
    if(k>=9 || z>=11e6f)return z;
    z=interpolate(z,row[k],row[k+1],nodes[k],k==8?row[9]:nodes[k+1]);
    if(m.p.fi==4 && z>=1e4f && z<1e5f)z=1e4f*curve(z/1e4f,hf);
    if(m.p.level==3 && z>=1e6f && z<=1e7f)z=1e6f*curve(z/1e6f,lv);
    if(z<=.1f)z=8.0002f*z*z*z-1.1121f*z*z+1.0709f*z+.0022f;
    if(m.p.fi<2 && z>.1f && z<.2f)z+=.01f;
    return z>0?z:0;
}

/* Dimensionless model parameters. Apply the empirical X scale last.
   A = this meter's raw 1 ohm CAL knot. Normalize Z by A before removing
   the short. For G = g*(1+j*t), enforce |S + 1/G| = 1 at the 1 ohm load.
   The positive root fixes g. All terms except A and Z are constant. */
#include "hyb_profile.h"
static int hybrid(float *re,float *im,float mag,const float *row){
    const float sr=VL_SHORT_RE, sx=VL_SHORT_IM, t=VL_PHASE_TAN;
    const float proj=sr-t*sx;
    const float denom=(1.f-sr*sr-sx*sx)*(1.f+t*t);
    const float g=(proj+sqrtf(proj*proj+denom))/denom;
    if(!cal_reference_ok(row[1],1.f) || !(row[1]>row[0] && row[2]>row[1]))return 0;
    float r=*re/row[1]-sr,x=*im/row[1]-sx;
    float k=1.f;
    if(mag>row[1])k=((row[1]-row[0])/(mag-row[0]))*
        (1.f+9.f*((mag-row[1])/(row[2]-row[1])));
    if(!(k>=.5f && k<=2.f))return 0;
    *re=k*g*(r-t*x);
    *im=k*g*(x+t*r)*VL_X_SCALE;
    return 1;
}

static const MeterResult *fault(unsigned status){
    reset_filter();
    m.settle=1;
    m.out=(MeterResult){.mode=m.mode,.status=status};
    return &m.out;
}

/* Compute all fields once for this group, then filter the same snapshot.
   The series/parallel conversion is derived from admittance. */
enum { PATH_FN, PATH_VL, PATH_HIGH_R };
__attribute__((noipa))
static const MeterResult *convert(float mag,float phi,float re,float im,int path,uint32_t ms){
    MeterResult *r=&m.out;
    unsigned idx=5*m.p.level+m.p.fi;
    const float *row=cal?cal->z[idx]:nodes;
    float w=6.28318530718f*meter_hz[m.p.fi];
    float co=cosf(phi),si=sinf(phi);
    *r=(MeterResult){.status=M_OK,.mode=m.mode,.uncal=mag};
    r->open_c=mag>0?fabsf(si)/(w*mag):0;
    r->short_l=mag*fabsf(si)/w;
    if(path==PATH_VL || path==PATH_HIGH_R){
        if(path==PATH_VL){
            if(m.method!=M_VLASOV || !cal || m.p.ref!=VL_REF || mag>row[2])
                return fault(M_LIMIT);
            if(m.raw_iq && m.fixed){
                // Explicit USB diagnostics only. Never an automatic fallback.
                r->flags=M_IQ;
            }else{
                if(m.p.gu!=VL_U || m.p.gi!=VL_I || !vl_supported(m.p.fi,m.p.level) ||
                   !hybrid(&re,&im,mag,row))return fault(M_LIMIT);
                r->flags=M_HYB;
            }
        }else r->flags=M_EST;
        r->z=length(re,im);
        r->rs=re;
        r->x=im;
        phi=atan2f(im,re);
    }else{
        unsigned k;
        float z=correction(mag,row,&k);
        r->rs=z*fabsf(co);
        /* OEM uses the raw magnitude for X in high-frequency upper intervals. */
        r->z=((m.p.fi==4 && k>=6) || (m.p.fi==3 && k>=7))?mag:z;
        r->x=r->z*si;
        if(r->z==0)phi=0;
    }
    r->theta=phi*57.295779513f;
    if(m.mode==M_AUTO)r->mode=r->theta< -10?M_C:r->theta>10?M_L:M_R;
    if(m.mode==M_D){
        r->mode=M_R;
        r->flags|=M_CONT;
        if(mag<50)r->flags|=M_BEEP;
    }
    float x=fabsf(r->x),rs=fabsf(r->rs),sq=rs*rs+x*x;
    float offset=cal?cal->c_uF[idx]*1e-6f:0;
    r->q=rs>0?x/rs:0;
    r->d=x>0?rs/x:0;
    r->rp=rs>0?sq/rs:0;
    r->cs=x>0?1.f/(w*x)-offset:0;
    r->cp=sq>0?x/(w*sq)-offset:0;
    if(r->cs<0)r->cs=0;
    if(r->cp<0)r->cp=0;
    r->ls=(path==PATH_VL?r->x:x)/w;
    r->lp=x>0?sq/(w*x):0;
    if(path==PATH_VL && r->x<0)r->lp=-r->lp;
    if(r->z>=1e4f){
        r->flags|=M_PARALLEL;
        r->r=r->rp;r->c=r->cp;r->l=r->lp;
    }else{
        r->r=r->rs;r->c=r->cs;r->l=r->ls;
    }
    r->value=r->raw=r->mode==M_C?r->c:r->mode==M_L?r->l:r->r;
    // Near the measured OPEN, stray C can look like henries once |X|
    // is used for Lp. Test the signed phase BEFORE smoothing. For L,
    // allow a factor of two in admittance relative to the OPEN gate.
    // In R keep the calibrated resistor interval and use the narrower
    // C dimming band. A negative phase alone does not establish OPEN.
    bool stray=false;
    if((m.manual || m.sweep) && path==PATH_FN && r->theta<=-45.f){
        float ceiling=meter_open_ceiling(m.p.fi,m.p.level);
        stray=(m.mode==M_L && mag>=.5f*ceiling) ||
              (m.mode==M_R && cal && mag>row[8] && mag>=.75f*ceiling);
    }
    // The factory OPEN row and 10 MOhm gate are defined in the stock
    // amplitude domain. The H1 path already qualified the real conductance.
    if(path!=PATH_HIGH_R && (stray || mag>1e7f || (cal && mag>=.98f*row[9]) ||
       (r->mode==M_R && r->r>1e7f) || (r->mode==M_C && !r->c && mag>1e5f))){
        reset_filter();
        r->value=r->raw=0;
        r->status=M_OPEN;
    // The scan table has no phase column or dim state. Do not turn
    // capacitive X into a positive inductance (or vice versa) via |X|.
    }else if(m.sweep && ((m.mode==M_L && r->x<=0) || (m.mode==M_C && r->x>=0))){
        return fault(M_LIMIT);
    }else if(!isfinite(r->value))return fault(M_LIMIT);
    else filter_lcr(r,ms);
    return r;
}

/* A dedicated passive-contact test. 1 or 10 kHz, 0.6 V, 100 ohms, U1/I1.
 * One settled U/I pair per observation. Avoid an AGC change or a trimmed
 * mean suppressing a break. No current is OPEN only with drive present. */
const MeterResult *meter_contact(const u16 *u,const u16 *i,unsigned returning){
    // The correlator needs exactly the first half-period of I plus
    // the sum over the full period. Preserve both at full precision.
    static u16 last_i[100];
    static unsigned saved,previous_sum;
    unsigned prior=saved;
    bool reverse=false;
    saved=0;
    if(m.skip){--m.skip;return NULL;}
    if(!u || !i || m.mode!=M_R || (m.p.fi!=2 && m.p.fi!=3) || m.p.level!=1 ||
       m.p.wave!=M_SINE || m.p.side || m.p.gu!=1 || m.p.gi!=1 || m.p.ref!=100)
        return fault(M_LIMIT);
    // The short CONTACT dwell leaves exactly two periods. Ignore the
    // entire first one after switching U/I and use the final 100 us.
    if(m.p.fi==3){u+=150;i+=150;}
    Span su=span(u,50,250),si=span(i,50,250);
    if(clipped(su) || clipped(si))return fault(M_LIMIT);
    // A brief reconnection can cover I[n-1] and U[n] only. These are
    // adjacent windows, also two whole cycles apart. Require a current
    // pulse starting from OPEN. Never reuse it across gaps or after a hit.
    if(returning && m.p.fi==3){
        unsigned swing=si.hi-si.lo;
        if(prior && swing*2<=prior && (unsigned)(su.hi-su.lo)*2<prior){
            reverse=true;
        }else if(m.out.status==M_OPEN && swing>=128){
            memcpy(last_i,i+50,sizeof last_i);
            previous_sum=0;
            for(unsigned k=50;k<250;k++)previous_sum+=i[k];
            saved=swing;
        }
    }
    if(!reverse && si.hi-si.lo<32)return fault(su.hi-su.lo>=128 ? M_OPEN:M_BUSY);
    float phi,mag;
    if(reverse){
        unsigned sum=0;
        for(unsigned k=50;k<250;k++)sum+=u[k];
        mag=stock_half(u+50,last_i,200,&phi,sum,previous_sum);
    }else mag=stock(u,i,200,&phi);
    if(!(mag<1e6f))return fault(M_OPEN);
    unsigned k;
    float z=correction(mag,cal?cal->z[5*m.p.level+m.p.fi]:nodes,&k);
    m.out=(MeterResult){.mode=M_R,.status=M_OK,.value=z,.raw=z,.z=z,.uncal=mag,
        .rs=z*fabsf(cosf(phi)),.r=z*fabsf(cosf(phi)),.x=z*sinf(phi)};
    return &m.out;
}

static unsigned pairs_per_group(void){
    if(m.mode==M_D)return 5;
    if(m.method==M_VLASOV)return VL_PAIRS;
    if(m.p.fi<2)return m.speed==M_PRECISION ? 10 : 5;
    if(m.speed==M_FAST)return 12;
    return m.speed==M_PRECISION ? 80 : 24;
}

unsigned meter_result_timeout(void){
    // Two full groups and a guard, including the slowest 400 ms group.
    // The sample watchdog is separate. A stream may never complete a group.
    static const unsigned pair_us[]={40000,33334,4000,2000,4200};
    if(m.mode==M_D)return 100;
    if(m.mode==M_V)return 250;
    unsigned group_ms=(pairs_per_group()*pair_us[m.p.fi]+999)/1000;
    unsigned budget=2*group_ms+80;
    return budget<250 ? 250 : budget;
}

#include "small_l.inc"

static const MeterResult *resistance_group(float g,float b,uint32_t ms){
    // Enter at <=11.5 Mohm and hold through 12 Mohm. A true open, a
    // reversed in-phase component or a strongly reactive load cannot
    // produce a resistance by taking an absolute value or clamping G.
    float min_g=m.high_contact ? 1.f/12e6f : 1.f/11.5e6f;
    if(!(g>=min_g))return fault(M_OPEN);
    if(fabsf(b)>4.f*g)return fault(M_LIMIT);
    float yy=g*g+b*b;
    float re=g/yy,im=-b/yy;
    m.high_contact=true;
    return convert(length(re,im),atan2f(im,re),re,im,PATH_HIGH_R,ms);
}

const MeterResult *meter_feed(const u16 *u,const u16 *i,const u16 *j1,uint32_t ms){
    if(m.mode==M_V || !u || !i)return NULL;
    if(m.mode==M_D && !j1){diode_start();return fault(M_BUSY);}
    if(m.skip){--m.skip;return NULL;}
    if(m.mode==M_D && m.p.wave!=M_SINE){
        m.last=ms;m.busy=0;
        return diode(u,i,j1,ms);
    }
    int vl=m.method==M_VLASOV;
    bool folded=vl && m.p.fi==4;
    unsigned start=folded?40:50,end=folded?360:m.p.fi==4?90:250;
    Span su=span(u,start,end),si=span(i,start,end);
    observe(su,si,ms);
    if(m.last && ms-m.last>=250){m.range_count=m.overload=0;reset_filter();}
    m.last=ms;
    if(vl)return small_l_pair(u,i,su,si,ms);
    /* Check for a release even on a clipped U frame. No stale continuity
       beep may survive removal or insertion of a different load. */
    if(m.mode==M_D && (leave_continuity(j1) ||
       ((clipped(su) || si.hi-si.lo<16) && m.ac_age>=12))){
        diode_start();return fault(M_BUSY);
    }
    if(retune(su,si))return fault(M_BUSY);
    /* Open tips select 10k. An abrupt load can rail I even at x1.
       On all regular LCR modes use the ordinary magnitude boundary
       for range selection only, as observed on 1.5.5. Never classify,
       filter or publish a clipped pair. Require a bipolar I swing,
       usable U and three consecutive candidates before the low probe. */
    float phi;
    if(m.mode!=M_D && m.p.ref==10000 && m.p.gi==1 && clipped(si) &&
       !clipped(su) && si.lo<1024 && si.hi>3072 &&
       stock(u,i,m.p.fi==4?40:200,&phi)<m.p.ref){
        m.range_count=0;
        if(++m.overload>=3){set_range(100);++recoveries;}
        return fault(M_BUSY);
    }
    m.overload=0;
    if(clipped(su) || clipped(si)){
        m.range_count=0;
        return fault(M_LIMIT);
    }
    float mag=stock(u,i,m.p.fi==4?40:200,&phi);
    if(change_range(mag))return NULL;
    if(m.mode==M_D){
        if(m.ac_age<12)++m.ac_age;
        else if(mag>=50){
            diode_start();return fault(M_BUSY);
        }
    }
    if(!(mag<1e10f))return fault(M_OPEN);
    // Gain/range changes invalidate all four accumulators together.
    bool high=m.high_r && m.p.ref==10000;
    if(high){
        float g,b;
        if(!admittance(u,i,&g,&b))return fault(M_BUSY);
        collect(&m.conductance,g);
        collect(&m.susceptance,b);
    }
    collect(&m.magnitude,mag);
    collect(&m.angle,phi);
    if(++m.count<pairs_per_group())return NULL;
    mag=trimmed(&m.magnitude);
    phi=trimmed(&m.angle);
    float g=high ? trimmed(&m.conductance) : 0;
    float b=high ? trimmed(&m.susceptance) : 0;
    reset_group();m.busy=0;
    m.settle=0;
    // Keep the 1 Mohm calibration point on the factory estimator.
    // Use H1 only above ~1.1 Mohm and within its low-admittance band.
    if(high && g<.9e-6f && fabsf(b)<1.5e-6f)
        return resistance_group(g,b,ms);
    m.high_contact=false;
    return convert(mag,phi,0,0,PATH_FN,ms);
}
