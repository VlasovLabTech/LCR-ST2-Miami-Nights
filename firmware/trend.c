/* Voltage history. Only the foreground writes these rings. The LCD gets
 * a snapshot of pixel coordinates, never a pointer into changing history. */
#include "app.h"
#include <math.h>
#include <string.h>

enum { N=PLOT_WIDTH, LAST=N-1, HEIGHT=PLOT_HEIGHT-1 };
static const uint16_t period[TRACE_WINDOWS]={40,240,1200,8}; // 10, 60, 300, 2 s
const uint16_t trend_spans[10]={20,50,100,200,500,1000,2000,5000,10000,20000};
typedef TrendTrace Trace;
_Static_assert((int)N==(int)TRACE_COLUMNS,"history width");
#define series (hal_trend_memory())
static struct {
    uint32_t now,shrink_at,edge,last,trip;
    int floor,ceiling,center,cursor;
    float filtered;
    uint8_t centered,auto_valid,shrinking,armed,pending,tripped,primed;
} g;

bool trend_sane(const TrendConfig *p){
    return p->low>=-3000 && p->high<=3000 && p->low<p->high && p->window<TRACE_WINDOWS &&
        p->axis<=Y_REL && p->span<10 && p->trace<TRACE_MODES && p->watch<=TRACE_TRIGGER && p->lpf<=2;
}
static int mv(float x){return (int)(x*1000.f+(x<0?-.5f:.5f));}
static int maximum(int x,int y){return x>y?x:y;}
static int minimum(int x,int y){return x<y?x:y;}
static int clamp(int x,int low,int high){return maximum(low,minimum(high,x));}
static unsigned window(void){return cfg.trend.window;}
static unsigned width_ms(void){return period[window()];}
static unsigned index_at(const Trace *s,unsigned x){return (s->head+1+x)%N;}
static int mean(const Trace *s,unsigned i){
    int count=s->n[i],v=s->sum[i];
    return (v+(v<0?-count:count)/2)/count;
}
static void reset_trigger(void){
    g.pending=g.armed=g.tripped=0;
}
void trend_begin(uint32_t now){
    memset(&g,0,sizeof g);g.now=now;
    for(unsigned k=0;k<TRACE_WINDOWS;k++){
        Trace *s=series+k;
        s->since=now;s->head=0;memset(s->n,0,sizeof s->n);
    }
}
void trend_configure(bool recenter){
    g.auto_valid=g.shrinking=0;
    if(recenter && cfg.trend.axis==Y_REL){
        g.centered=valid_result();
        if(g.centered)g.center=mv(a.live.value);
    }
}
bool trend_pending(void){return g.tripped;}
void trend_gap(void){g.pending=g.primed=0;}
static void advance(uint32_t now){
    g.now=now;
    for(unsigned k=0;k<TRACE_WINDOWS;k++){
        Trace *s=series+k;
        uint32_t steps=(now-s->since)/period[k];
        if(!steps)continue;
        s->since+=steps*period[k];
        if(steps>=N){
            memset(s->n,0,sizeof s->n);
            s->head=0;
        }else while(steps--){
            if(++s->head==N)s->head=0;
            s->n[s->head]=0;
        }
    }
}
static int trigger_x(void){
    if(!g.tripped)return PLOT_NONE;
    unsigned dt=g.now-g.trip,partial=g.now-series[window()].since;
    unsigned back=dt<=partial?0:1+(dt-partial-1)/width_ms();
    return back<N?LAST-(int)back:PLOT_NONE;
}
static unsigned cursor_age(void){
    if(g.cursor==LAST)return 0;
    return g.now-series[window()].since+(LAST-g.cursor-1)*width_ms()+width_ms()/2;
}
void trend_hold(uint32_t now){
    advance(now);
    if(a.held){
        int x=trigger_x();
        const Trace *s=&series[window()];
        g.cursor=LAST;
        if(x!=PLOT_NONE)g.cursor=x;
        else for(int i=LAST;i>=0;i--){
            if(s->n[index_at(s,i)]){g.cursor=i;break;}
        }
    }else{
        reset_trigger();
        g.primed=0;
        a.live=(MeterResult){0};
    }
}
void trend_clock(uint32_t now){
    advance(now);
    if(!g.tripped || !elapsed(now,g.trip,width_ms()*(N/5)))return;
    // Keep roughly four fifths of the screen before the trip. The same
    // acquisition stop and cursor as a manual HOLD are used for review.
    a.held=1;a.blank=0;a.refresh=1;a.idle=now;
    trend_hold(now);
    hal_stop();
}
static void trigger(int x,uint32_t now){
    if(cfg.trend.watch!=TRACE_TRIGGER || g.tripped || a.dialog)return;
    unsigned side=x<cfg.tools.low*10?1:x>cfg.tools.high*10?2:0;
    // Enter the normal band before arming. A disconnected (0 V) probe
    // at page entry must not immediately freeze an otherwise empty plot.
    if(!side){g.armed=1;g.pending=0;return;}
    if(!g.armed)return;
    if(g.pending!=side){g.pending=side;g.edge=now;}
    if(elapsed(now,g.edge,watch_delay_ms())){
        g.trip=g.edge;g.tripped=1;g.pending=0;
        sound_play(FX_WATCH);
    }
}
void trend_sample(MeterResult *v,uint32_t now){
    advance(now);
    if(v->mode!=M_V || v->status!=M_OK || !(fabsf(v->raw)<=30.f)){
        trend_gap();return;
    }
    // Same calibrated sample for the header, USB value and all four rings.
    // The trigger, USB raw_V and peak counters remain upstream of the LPF.
    uint32_t dt=now-g.last;
    if(dt>=40)trend_gap();
    float y=v->raw;
    if(cfg.trend.lpf && g.primed){
        float tau=cfg.trend.lpf==1?5.f:10.f;
        float alpha=1.f-expf(-(float)(dt?dt:1)/tau);
        y=g.filtered+alpha*(y-g.filtered);
    }
    v->value=g.filtered=y;
    v->reverse=y<0;
    g.primed=1;
    int x=mv(y),raw=mv(v->raw);
    for(unsigned k=0;k<TRACE_WINDOWS;k++){
        Trace *s=series+k;
        unsigned i=s->head;
        if(!s->n[i]){
            s->lo[i]=s->hi[i]=x;s->sum[i]=0;
            s->raw_lo[i]=s->raw_hi[i]=raw;
        }
        s->raw_lo[i]=minimum(s->raw_lo[i],raw);
        s->raw_hi[i]=maximum(s->raw_hi[i],raw);
        s->last[i]=x;
        s->lo[i]=minimum(s->lo[i],x);s->hi[i]=maximum(s->hi[i],x);
        if(s->n[i]<UINT16_MAX){s->sum[i]+=x;s->n[i]++;}
    }
    if(!g.centered){g.center=x;g.centered=1;}
    g.last=now;
    trigger(raw,now);
}
void trend_key(unsigned key){
    TrendConfig *p=&cfg.trend;
    if(key==(HAL_CENTER|LONG_KEY)){
        if(!a.held)reset_trigger();
        tool_control(key);return;
    }
    unsigned button=key&~LONG_KEY;
    if(a.held && (button==HAL_NEXT || button==HAL_PREV)){
        int step=(key&LONG_KEY)?10:1;
        int next=g.cursor+(button==HAL_NEXT?step:-step);
        g.cursor=clamp(next,0,LAST);
        sound_play(next!=g.cursor?FX_LIMIT:FX_TICK);
        return;
    }
    if(key==HAL_CENTER && !a.held){
        a.focus=(a.focus+1)%3;return;
    }else if(key==HAL_PREV || key==HAL_NEXT){
        // Keep the event and its post-trigger interval on the same timebase.
        if(g.tripped){sound_play(FX_LIMIT);return;}
        if(a.focus==2){
            p->axis=(p->axis+(button==HAL_NEXT?1:2))%3;
            trend_configure(true);
        }else if(a.focus==1)p->window=(p->window+(button==HAL_NEXT?1:3))%TRACE_WINDOWS;
        else return;
        g.auto_valid=0;
    }else if(key==(HAL_PREV|LONG_KEY) || key==(HAL_NEXT|LONG_KEY) ||
             (a.held && key==HAL_CENTER)){
        p->trace=(p->trace+(button==HAL_PREV?TRACE_MODES-1:1))%TRACE_MODES;
        g.auto_valid=0;
    }else return;
    a.dirty=1;
    sound_play(FX_MODE);
}

/* Quantised 1/2/5 divisions. Expand as soon as the trace would clip.
 * A narrower range must remain useful for two seconds before switching. */
static void scale_y(int lo,int hi){
    const TrendConfig *p=&cfg.trend;
    if(p->axis==Y_FIXED){g.floor=10*p->low;g.ceiling=10*p->high;return;}
    if(p->axis==Y_REL){
        int half=trend_spans[p->span]/2;
        g.floor=g.center-half;g.ceiling=g.center+half;return;
    }
    if(p->watch){
        lo=minimum(lo,10*cfg.tools.low);
        hi=maximum(hi,10*cfg.tools.high);
    }
    if(lo>hi){lo=0;hi=5000;}
    int d=maximum(hi-lo,50),step=1;
    while(step*100<=d)step*=10;
    if(step*50<=d)step*=5;
    else if(step*20<=d)step*=2;
    int lower=lo-maximum(5,d/10),upper=hi+maximum(5,d/10);
    lower=(lower-(lower<0?step-1:0))/step*step;
    upper=(upper+(upper>0?step-1:0))/step*step;
    if(g.auto_valid && lo>=g.floor && hi<=g.ceiling){
        if((upper-lower)*4>=(g.ceiling-g.floor)*3){g.shrinking=0;return;}
        if(!g.shrinking){g.shrinking=1;g.shrink_at=g.now;}
        if(!elapsed(g.now,g.shrink_at,2000))return;
    }
    g.auto_valid=1;g.shrinking=0;g.floor=lower;g.ceiling=upper;
}
static int ordinate(int x){
    if(x>g.ceiling)return PLOT_HIGH;
    if(x<g.floor)return PLOT_LOW;
    int range=g.ceiling-g.floor;
    return ((g.ceiling-x)*HEIGHT+range/2)/range;
}
static int limit_line(int mv){
    return mv<g.floor || mv>g.ceiling?PLOT_NONE:ordinate(mv);
}
/* A signed voltage or time offset in thousandths. At most -300.000. */
static void number(char *out,int x,unsigned digits){
    if(x<0){*out++='-';x=-x;}
    unsigned whole=x/1000;
    if(whole>=100)*out++='0'+whole/100;
    if(whole>=10)*out++='0'+(whole/10)%10;
    *out++='0'+whole%10;
    if(digits)*out++='.';
    for(unsigned div=100;digits;--digits,div/=10)*out++='0'+(x/div)%10;
    *out=0;
}
static void label(char *dst,int x){number(dst,x,3);strcat(dst," V");}
void trend_view(UiView *v){
    const TrendConfig *p=&cfg.trend;
    const Trace *s=&series[window()];
    UiPlot *b=&v->plot;
    strcpy(v->title,"TREND");
    v->level=p->lpf;
    b->window=p->window;b->axis=p->axis;b->trace=p->trace;b->watch=p->watch;
    b->cursor=a.held?g.cursor:PLOT_NONE;b->trigger=trigger_x();
    b->low=b->high=PLOT_NONE;
    if(a.held){
        number(v->value,-(int)cursor_age(),3);strcat(v->value,"s");
    }else if(valid_result())label(v->value,mv(a.live.value));
    else strcpy(v->value,a.live.status==M_LIMIT?"OL":"--");
    strcpy(v->status,!a.source?"NO CAL":g.tripped?"TRIG":p->watch==TRACE_TRIGGER?
            (g.armed?"ARM":"WAIT"):p->watch?"LIM":"");
    int lo=32000,hi=-32000,raw_lo=32000,raw_hi=-32000;
    int64_t total=0;
    uint32_t count=0;
    for(unsigned i=0;i<N;i++)if(s->n[i]){
        if(p->trace!=TRACE_MINMAX){
            int y=p->trace==TRACE_LIVE?s->last[i]:mean(s,i);
            lo=minimum(lo,y);hi=maximum(hi,y);
            if(p->trace==TRACE_AVG){total+=s->sum[i];count+=s->n[i];}
        }else{
            lo=minimum(lo,s->lo[i]);hi=maximum(hi,s->hi[i]);
            raw_lo=minimum(raw_lo,s->raw_lo[i]);raw_hi=maximum(raw_hi,s->raw_hi[i]);
        }
    }
    scale_y(lo,hi);
    int range=g.ceiling-g.floor;
    for(int k=0;k<3;k++){
        int x=g.ceiling-k*range/2;
        unsigned digits=x%10?3:x%100?2:1;
        number(b->scale[k],x,digits);
    }
    if(p->watch){
        b->low=limit_line(10*cfg.tools.low);
        b->high=limit_line(10*cfg.tools.high);
    }
    for(int x=0;x<N;x++){
        unsigned i=index_at(s,x);
        if(!s->n[i])b->top[x]=b->bottom[x]=PLOT_NONE;
        else if(p->trace==TRACE_LIVE)b->top[x]=b->bottom[x]=ordinate(s->last[i]);
        else if(p->trace==TRACE_AVG)b->top[x]=b->bottom[x]=ordinate(mean(s,i));
        else {b->top[x]=ordinate(s->hi[i]);b->bottom[x]=ordinate(s->lo[i]);}
    }
    if(a.held){
        unsigned i=index_at(s,g.cursor);
        count=s->n[i];total=s->sum[i];
        if(count){raw_lo=s->raw_lo[i];raw_hi=s->raw_hi[i];}
        else {raw_lo=1;raw_hi=0;}
    }
    strcpy(v->field[0],"--");strcpy(v->field[1],"--");
    if(p->trace!=TRACE_MINMAX){
        if(p->trace==TRACE_LIVE){
            // Copy the same formatted voltage (including OL / --) as the header.
            // In HOLD the header is a time, so inspect the selected column instead.
            if(!a.held)strcpy(v->field[0],v->value);
            else if(count)label(v->field[0],s->last[index_at(s,g.cursor)]);
        }else if(count)label(v->field[0],(int)((total+(total<0?-(int)count:(int)count)/2)/count));
        static const char *const steps[]={"40 ms/PX","240 ms/PX","1.2 s/PX","8 ms/PX"};
        strcpy(v->field[1],steps[window()]);
    }else if(raw_lo<=raw_hi){
        label(v->field[0],raw_lo);label(v->field[1],raw_hi);
    }
}
void trend_report(Report *p){
    p->r=p->status==M_OK?a.live.raw:NAN;
    p->x=N*width_ms();
    // ST2B Trend bits 1..4 already belong to axis and watch. Bit 5 selects LIVE.
    unsigned trace=cfg.trend.trace==TRACE_LIVE ? 32 : cfg.trend.trace;
    p->z=trace+2*cfg.trend.axis+8*cfg.trend.watch;
    p->d=a.held?(float)cursor_age():NAN;
    p->q=g.tripped?(float)(g.now-g.trip):NAN;
}
