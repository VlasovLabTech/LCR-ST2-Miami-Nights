/* Single owner: foreground only. The DMA ring belongs to HAL. Neither
 * rendering nor USB consumes it directly. The frozen copy survives HOLD. */
#include "app.h"
#include "scope.h"
#include <string.h>
#include <math.h>

static const uint32_t div_us[]={10,20,50,100,200,500,1000,2000,5000,10000,20000,50000,100000,200000};
static const uint16_t y_mv[]={0,5,10,20,50,100,200,500,1000,2000,5000,10000,20000};
enum { BASES=sizeof div_us/sizeof *div_us, SCALES=sizeof y_mv/sizeof *y_mv };
static struct {
    WaveInfo info;
    uint32_t since,at,last_ok;
    uint16_t cursor;
    uint8_t scale;
    bool valid,running;
    float hz,lsb;
} wave;

void wave_reset(void){
    memset(&wave,0,sizeof wave);
    wave.info.base=BASES-1;
    wave.info.gain=1;
    wave.cursor=WAVE_N/2;
}

void wave_begin(uint32_t now){
    WaveInfo *w=&wave.info;
    wave.valid=false;
    wave.hz=0;
    meter_start(M_V,2,0,M_FNIRSI,M_FAST);
    wave.since=wave.last_ok=now;
    wave.at=now-40;
    a.n=0;
    a.live=(MeterResult){.mode=M_V,.status=M_BUSY};
    ++a.seq;
    w->flags=0;
    w->step=div_us[w->base]*144u/40;
    const MeterCal *cal=meter_table();
    w->cal_q15=cal ? (unsigned)(cal->dc*32768.f+.5f) : 32768;
    wave.lsb=(21.f*3.3f/4095.f)*(w->cal_q15/32768.f)/w->gain;
    wave.running=hal_wave_start(w->step,w->gain,&w->ref16);
}

bool wave_set(uint32_t base,uint32_t gain,uint32_t edge,uint32_t now){
    if(a.page!=UI_SCOPE || (a.dialog!=NORMAL && a.dialog!=TOOL_EDIT) || a.held || a.off || a.low || a.sleeping ||
       a.notice || a.save_warning || hal_guard_status() || a.remote.token ||
       (base>=BASES && base!=255) || (edge>2 && edge!=255) ||
       gain>32 || (gain && (gain&(gain-1))))return false;
    WaveInfo *w=&wave.info;
    if(base==255)base=w->base;
    if(!gain)gain=w->gain;
    if(edge==255)edge=w->edge;
    if(base!=w->base || gain!=w->gain || edge!=w->edge){
        bool restart=base!=w->base || gain!=w->gain;
        scope_cancel();
        w->base=base;
        w->gain=gain;
        w->edge=edge;
        if(restart)wave_begin(now);
        else {wave.valid=false;w->flags=0;wave.at=now-40;a.n=0;a.live=(MeterResult){.mode=M_V,.status=M_BUSY};}
        a.refresh=1;
    }
    return true;
}

static float volts(float code){
    return (code-wave.info.ref16/16.f)*wave.lsb;
}

static void extent(const uint16_t *p,unsigned n,unsigned *lo,unsigned *hi){
    unsigned l=p[0],h=l;
    for(unsigned i=1;i<n;i++){
        unsigned v=p[i];
        if(v<l)l=v;
        if(v>h)h=v;
    }
    *lo=l;*hi=h;
}

// Search the previous window as well. A small hysteresis on both sides
// keeps ADC chatter from arming on a flat line. No fabricated samples.
static unsigned align_window(const uint16_t *p,unsigned n,unsigned edge){
    unsigned last=n-WAVE_N;
    if(!edge)return last;
    unsigned lo,hi;
    extent(p+last,WAVE_N,&lo,&hi);
    if(hi-lo<6)return last;
    unsigned mid=(lo+hi)/2,band=(hi-lo)/10+1;
    bool armed=false;
    unsigned crossing=0,chosen=0;
    for(unsigned i=0;i<n;i++){
        unsigned v=p[i];
        if(edge==1 ? v<=mid-band : v>=mid+band){armed=true;crossing=0;}
        if(!armed)continue;
        if(edge==1 ? v<mid : v>mid)crossing=0;
        else if(!crossing)crossing=i;
        if(edge==1 ? v>=mid+band : v<=mid-band){
            if(crossing>=WAVE_TRIGGER && crossing<=last+WAVE_TRIGGER)chosen=crossing;
            armed=false;
        }
    }
    if(!chosen)return last;
    wave.info.flags|=WAVE_SYNC;
    return chosen-WAVE_TRIGGER;
}

// Estimate a period only when at least two rising crossings are qualified.
// Linearly interpolate the middle crossing. Reject very short or irregular cycles.
static float frequency(const uint16_t *p,unsigned lo,unsigned hi){
    if(hi-lo<6)return 0;
    float mid=.5f*(lo+hi),band=.12f*(hi-lo);
    float first=0,last=0,crossing=0,shortest=WAVE_N,longest=0;
    unsigned count=0;
    bool armed=false;
    for(unsigned i=1;i<WAVE_N;i++){
        if(p[i-1]<=mid-band){armed=true;crossing=0;}
        if(!armed)continue;
        if(p[i-1]<mid && p[i]>=mid)
            crossing=i-1+(mid-p[i-1])/(p[i]-p[i-1]);
        if(p[i]<mid+band || !crossing)continue;
        if(!count)first=crossing;
        else{
            float gap=crossing-last;
            if(gap<shortest)shortest=gap;
            if(gap>longest)longest=gap;
        }
        count++;last=crossing;
        armed=false;
    }
    if(count<2 || shortest<5 || longest>1.20f*shortest)return 0;
    return ((float)HAL_HZ/wave.info.step)*(count-1)/(last-first);
}

void wave_reply(void){
    if(wave.valid)scope_wave(&wave.info,hal_wave_held());
}

void wave_poll(uint32_t now){
    if(!wave.running){
        if(elapsed(now,wave.since,250))wave_begin(now);
        return;
    }
    if(!elapsed(now,wave.at,40))return;
    wave.at=now;
    const uint16_t *raw;
    int n=hal_wave_read(&raw);
    if(n<0 || (!n && elapsed(now,wave.last_ok,div_us[wave.info.base]/100+350))){
        // Includes a battery poll: never splice across a rearm, nor resume
        // the previously selected LCR plan while the Scope page is active.
        wave_begin(now);
        return;
    }
    if(!n)return;
    WaveInfo *w=&wave.info;
    w->flags=0;
    unsigned offset=align_window(raw,n,w->edge);
    uint16_t *samples=hal_wave_held();
    memcpy(samples,raw+offset,WAVE_N*sizeof(uint16_t));
    unsigned lo,hi;
    extent(samples,WAVE_N,&lo,&hi);
    if(lo<=16 || hi>=4079)w->flags|=WAVE_CLIP;
    unsigned sum=0;
    for(unsigned i=0;i<WAVE_N;i++)sum+=samples[i];
    float mean=volts((float)sum/WAVE_N);
    a.min=volts(lo);a.max=volts(hi);
    a.live=(MeterResult){.mode=M_V,.status=(w->flags&WAVE_CLIP)?M_LIMIT:M_OK,
                         .value=mean,.raw=mean,.reverse=mean<0};
    ++a.n;
    w->seq=++a.seq;
    w->ms=now-((n-offset-1)*w->step+72000)/144000;
    wave.hz=w->flags&WAVE_CLIP ? 0 : frequency(samples,lo,hi);
    wave.last_ok=now;
    wave.valid=true;
    wave_reply();
}

void wave_report(Report *p){
    const WaveInfo *w=&wave.info;
    p->r=w->step ? (float)HAL_HZ/w->step : 0;
    p->x=w->gain;p->z=w->edge;p->d=w->base;p->q=w->flags;
}

void wave_key(unsigned key,uint32_t now){
    if(key==HAL_CENTER){
        if(!a.held)a.focus=(a.focus+1)%5;
        sound_play(FX_TICK);return;
    }
    unsigned plain=key&~LONG_KEY;
    if(plain!=HAL_NEXT && plain!=HAL_PREV)return;
    int dir=plain==HAL_NEXT?1:-1;
    if(a.held){
        int pos=wave.cursor+dir*((key&LONG_KEY)?40:1);
        wave.cursor=pos<0?0:pos>=WAVE_N?WAVE_N-1:pos;
        return;
    }
    int b=wave.info.base,g=wave.info.gain,e=wave.info.edge,scale=wave.scale;
    switch(a.focus){
    case 3:b+=dir;break;
    case 1:g=dir>0?g*2:g/2;break;
    case 2:e=(e+dir+3)%3;break;
    default:scale+=dir;break;
    }
    if(g<1 || scale<0 || scale>=SCALES || !wave_set(b,g,e,now)){
        sound_play(FX_LIMIT);return;
    }
    wave.scale=scale;
    sound_play(dir>0?FX_UP:FX_DOWN);
}

// Menu and quick controls share the same index domains. A change to the
// display scale never rearms the ADC or changes the value sent over USB.
int wave_option(unsigned id){
    switch(id){
    case 0:return wave.info.base;
    case 1:return __builtin_ctz(wave.info.gain);
    case 2:return wave.info.edge;
    case 3:return wave.scale;
    default:return 0;
    }
}

const char *wave_option_text(unsigned id,unsigned value){
    static const char *const times[]={"10us","20us","50us","100us","200us","500us",
        "1ms","2ms","5ms","10ms","20ms","50ms","100ms","200ms"};
    static const char *const gains[]={"X1","X2","X4","X8","X16","X32"};
    static const char *const edges[]={"FREE","RISE","FALL"};
    static const char *const scales[]={"AUTO","5mV","10mV","20mV","50mV","100mV","200mV",
        "500mV","1V","2V","5V","10V","20V"};
    static const char *const yes[]={"NO","YES"};
    switch(id){
    case 0:return value<BASES ? times[value] : NULL;
    case 1:return value<6 ? gains[value] : NULL;
    case 2:return value<3 ? edges[value] : NULL;
    case 3:return value<SCALES ? scales[value] : NULL;
    case 4:return value<2 ? yes[value] : NULL;
    default:return NULL;
    }
}

bool wave_option_set(unsigned id,int value,uint32_t now){
    if(!wave_option_text(id,value))return false;
    switch(id){
    case 0:return wave_set(value,0,255,now);
    case 1:return wave_set(255,1u<<value,255,now);
    case 2:return wave_set(255,0,value,now);
    case 3:wave.scale=value;return true;
    case 4:
        if(!value)return true;
        if(!wave_set(BASES-1,1,0,now))return false;
        a.focus=wave.scale=0;
        return true;
    default:return false;
    }
}

static void format_reading(char *out,float x,unsigned places,const char *suffix){
    unsigned mul=places==3 ? 1000 : places==2 ? 100 : places==1 ? 10 : 1;
    unsigned n=(unsigned)(fabsf(x)*mul+.5f);
    if(n && x<0)*out++='-';
    char reverse[12];
    unsigned len=0;
    do{
        if(len==places && places)reverse[len++]='.';
        reverse[len++]='0'+n%10;
        n/=10;
    }while(n || len<=places);
    while(len)*out++=reverse[--len];
    strcpy(out,suffix);
}

static void wave_label(char *out,float volts){
    if(fabsf(volts)<.9995f)format_reading(out,volts*1000.f,0,"mV");
    else format_reading(out,volts,2,"V");
}

static uint8_t wave_y(float x,float mid,float div){
    float px=40.f-(x-mid)*(20.f/div);
    return px<-.5f ? PLOT_HIGH : px>=80.5f ? PLOT_LOW : (uint8_t)(px+.5f);
}

void wave_view(UiView *v){
    UiPlot *b=&v->plot;
    const WaveInfo *w=&wave.info;
    const uint16_t *samples=hal_wave_held();
    b->cursor=b->trigger=b->high=b->low=PLOT_NONE;
    b->axis=wave.scale;
    b->window=w->base;
    strcpy(v->mode,wave_option_text(1,wave_option(1)));
    strcpy(v->unit,wave_option_text(2,w->edge));
    strcpy(v->label[0],wave_option_text(0,w->base));
    unsigned scale=wave.scale;
    if(!scale){
        scale=1;
        float range=wave.valid ? a.max-a.min : 0;
        while(scale+1<SCALES && range*1000.f>3.75f*y_mv[scale])scale++;
    }
    strcpy(v->label[1],wave_option_text(3,scale));
    b->trace=wave.valid;
    b->watch=w->flags;
    if(!wave.valid){
        memset(b->top,PLOT_NONE,sizeof b->top);
        strcpy(v->status,wave.running?"FILL":"RETRY");
        return;
    }
    strcpy(v->status,w->flags&WAVE_CLIP?"CLIP":a.held?"HOLD":w->flags&WAVE_SYNC?"SYNC":
           w->edge?"AUTO":"RUN");
    float div=y_mv[scale]/1000.f;
    float mid=wave.scale?0:(a.min+a.max)*.5f;
    if(!wave.scale && fabsf(mid)<div*.2f && fmaxf(fabsf(a.min),fabsf(a.max))<=div*2.f)mid=0;
    for(int k=0;k<3;k++)wave_label(b->scale[k],mid+(2-k*2)*div);
    b->low=wave_y(0,mid,div);
    if(w->flags&WAVE_SYNC)b->trigger=WAVE_TRIGGER*PLOT_WIDTH/WAVE_N;
    for(unsigned i=0;i<PLOT_WIDTH;i++){
        unsigned start=i*WAVE_N/PLOT_WIDTH,end=(i+1)*WAVE_N/PLOT_WIDTH;
        unsigned l,h;
        extent(samples+start,end-start,&l,&h);
        b->top[i]=wave_y(volts(h),mid,div);
        b->bottom[i]=wave_y(volts(l),mid,div);
    }
    if(a.held){
        b->cursor=wave.cursor*PLOT_WIDTH/WAVE_N;
        float us=wave.cursor*(float)w->step/144.f;
        if(us>=1000)format_reading(v->field[0],us/1000.f,2,"ms");
        else format_reading(v->field[0],us,2,"us");
        wave_label(v->field[1],volts(samples[wave.cursor]));
    }else{
        wave_label(v->field[0],a.max-a.min);
        if(wave.hz>=1000)format_reading(v->field[1],wave.hz*.001f,2,"kHz");
        else if(wave.hz>0)format_reading(v->field[1],wave.hz,2,"Hz");
        else strcpy(v->field[1],"--");
    }
}
