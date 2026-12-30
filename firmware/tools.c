/* WATCH, TIMER and passive CONTACT. Every observation comes from app_accept,
 * independent of display, key and HID intervals. All times are unsigned ms. */
#include "app.h"
#include <math.h>
#include <string.h>

enum { BELOW=1, ABOVE=2, BREAK=3 };
static const uint16_t delays[]={0,5,10,20,50,100,250,500,1000,2000};
unsigned watch_delay_ms(void){return delays[cfg.tools.delay];}
#define SIZE(x) (sizeof(x)/sizeof((x)[0]))

bool tool_sane(const ToolConfig *t){
    return t->low>=-3000 && t->high<=3000 && t->hyst>=1 &&
        2*(int)t->hyst<t->high-t->low && t->start>=-3000 && t->start<=3000 &&
        t->stop>=-3000 && t->stop<=3000 && t->start!=t->stop &&
        t->limit>=1 && t->limit<=100 && t->delay<SIZE(delays) &&
        t->break_delay<SIZE(delays) && t->first<=1 && t->once<=1 && t->repeat<=1;
}
void tool_stop(void){
    if(monitoring())a.run.phase=PAUSED;
    a.run.pending=0;
}
/* A gap cannot confirm persistence or a crossing. Retain the completed
 * history and mark an interrupted event's length unknown. */
void tool_gap(void){
    ToolRun *r=&a.run;
    if(a.page==UI_TREND){trend_gap();return;}
    if(!tool_page() || !monitoring())return;
    if(r->phase==ACTIVE){
        r->duration=UINT32_MAX;
        if((a.page==UI_WATCH && cfg.tools.first) ||
           (a.page==UI_CONTACT && cfg.tools.once)){r->phase=DONE;return;}
    }
    r->phase=a.page==UI_WATCH?ARMED:SEEK;
    r->stable=r->pending=r->side=0;
}
static void mark(unsigned side){
    ToolRun *r=&a.run;
    if(r->events<UINT32_MAX)r->events++;
    r->last_side=side;
    sound_play(a.page==UI_CONTACT?FX_BREAK:a.page==UI_TIMER?FX_TIMER:FX_WATCH);
}
static void edge_timer(int mv,uint32_t now){
    ToolRun *r=&a.run;
    const ToolConfig *t=&cfg.tools;
    int dir=t->start<t->stop?1:-1;
    int from=(mv-10*t->start)*dir, to=(mv-10*t->stop)*dir;
    if(r->phase==SEEK){
        if(from<0)r->phase=ARMED;
        return;
    }
    if(r->phase==ARMED && from>=0){r->phase=ACTIVE;r->since=now;}
    if(r->phase!=ACTIVE)return;
    r->duration=now-r->since;
    if(to>=0){
        mark(dir>0?ABOVE:BELOW);
        r->phase=t->repeat?SEEK:DONE;
    }
}
static void threshold(unsigned outside,bool recovered,unsigned delay,bool single,uint32_t now){
    ToolRun *r=&a.run;
    if(r->phase==ACTIVE){
        r->duration=now-r->since;
        if(!recovered)return;
        r->phase=single?DONE:ARMED;
        r->side=0;
        if(single)return;
    }
    if(!outside){r->pending=0;return;}
    if(!r->pending || outside!=r->side){
        r->since=now;r->side=outside;r->pending=1;
    }
    if(elapsed(now,r->since,delays[delay])){
        r->pending=0;r->phase=ACTIVE;
        r->duration=now-r->since;
        mark(outside);
    }
}
void tool_sample(const MeterResult *v,uint32_t now){
    if(!monitoring())return;
    ToolRun *r=&a.run;
    const ToolConfig *t=&cfg.tools;
    bool contact=a.page==UI_CONTACT;
    bool open=contact && v->status==M_OPEN;
    float x=v->raw;
    if(!open && (v->status!=M_OK || !isfinite(x) ||
        v->mode!=(contact?M_R:M_V))){tool_gap();return;}
    if(contact){
        // Establish a closed reference first. An unplugged pair at START
        // is not a break. Use the same release margin on subsequent closes.
        bool closed=!open && x<=.8f*t->limit;
        if(r->phase==SEEK){
            if(!closed){r->stable=0;return;}
            if(!r->stable)r->base=0;
            r->base+=x;
            if(++r->stable<3)return;
            r->base/=3;r->phase=ARMED;
        }
        if(open)r->open=1;
        else if(!r->have || x>r->peak)r->peak=x;
        r->have=1;
        threshold(open || x>=t->limit?BREAK:0,closed,t->break_delay,t->once,now);
        return;
    }
    if(!r->have || x<r->min)r->min=x;
    if(!r->have || x>r->max)r->max=x;
    r->have=1;
    // Compare at millivolt resolution. Avoid a 3.30 V sample triggering
    // just because its binary float representation is fractionally low.
    int mv=(int)(x*1000.f+(x<0?-.5f:.5f));
    if(a.page==UI_TIMER){edge_timer(mv,now);return;}
    int low=t->low*10,high=t->high*10,h=t->hyst*10;
    bool back=r->side==BELOW?mv>=low+h:mv<=high-h;
    threshold(mv<low?BELOW:mv>high?ABOVE:0,back,t->delay,t->first,now);
}

/* Preserve the 64-byte report. Each page defines its own fields. */
void tool_report(Report *p){
    ToolRun *r=&a.run;
    p->count=r->events;
    p->min=r->have?(a.page==UI_CONTACT?r->base:r->min):NAN;
    p->max=r->have?(a.page==UI_CONTACT?r->peak:r->max):NAN;
    p->d=(r->events || r->phase==ACTIVE) && r->duration!=UINT32_MAX?(float)r->duration:NAN;
    p->q=(float)(r->phase+8*r->last_side+32*r->open);
    if(a.page!=UI_CONTACT)p->r=p->status==M_OK?a.live.raw:NAN;
}

enum { LOW,HIGH,HYST,DELAY,FIRST,FROM,TO,REPEAT,LIMIT,BREAK_DELAY,ONCE,VOLUME,
       PLOT,AXIS,FIX_MIN,FIX_MAX,SPAN,TRIGGER,TREND_LPF,LPF,V_SPEED,V_STATS,TIME_DIV,GAIN,SYNC,Y_DIV,RESET_SCOPE };
static const char *const labels[]={"LOW","HIGH","HYSTERESIS","MIN TIME","CAPTURE",
    "START","STOP","CYCLE","LIMIT","MIN TIME","CAPTURE","SOUND",
    "TRACE","Y SCALE","FIX LOW","FIX HIGH","REL SPAN","WATCH","LOW PASS","LOW PASS","RESPONSE","STATS / ZERO",
    "TIME / DIV","GAIN","TRIGGER","VOLTS / DIV","RESET SCOPE"};
static const uint8_t volt_options[]={LPF,V_SPEED,V_STATS};
static const uint8_t scope_options[]={TIME_DIV,GAIN,SYNC,Y_DIV,RESET_SCOPE};
static const uint8_t plot_options[]={PLOT,TREND_LPF,AXIS,FIX_MIN,FIX_MAX,SPAN,TRIGGER,LOW,HIGH,DELAY,VOLUME};
static const uint8_t watch[]={LOW,HIGH,HYST,DELAY,FIRST,VOLUME},
    timer[]={FROM,TO,REPEAT,VOLUME},contact[]={LIMIT,BREAK_DELAY,ONCE,VOLUME};
static const uint8_t *rows(unsigned *count){
    if(a.page==UI_SCOPE){*count=SIZE(scope_options);return scope_options;}
    if(a.page==UI_VOLT){*count=SIZE(volt_options);return volt_options;}
    if(a.page==UI_TREND){*count=SIZE(plot_options);return plot_options;}
    if(a.page==UI_CONTACT){*count=SIZE(contact);return contact;}
    if(a.page==UI_TIMER){*count=SIZE(timer);return timer;}
    *count=SIZE(watch);return watch;
}
static int option(unsigned k){
    const ToolConfig *t=&cfg.tools;
    if(k>=TIME_DIV)return wave_option(k-TIME_DIV);
    switch(k){
    case LPF:return !voltage_raw();
    case V_SPEED:return cfg.v_pref>>1;
    case V_STATS:return 0;
    case LOW:return t->low;
    case HIGH:return t->high;
    case HYST:return t->hyst;
    case DELAY:return t->delay;
    case FIRST:return t->first;
    case FROM:return t->start;
    case TO:return t->stop;
    case REPEAT:return t->repeat;
    case LIMIT:return t->limit;
    case BREAK_DELAY:return t->break_delay;
    case ONCE:return t->once;
    case TREND_LPF:return cfg.trend.lpf;
    case PLOT:return cfg.trend.trace;
    case AXIS:return cfg.trend.axis;
    case FIX_MIN:return cfg.trend.low;
    case FIX_MAX:return cfg.trend.high;
    case SPAN:return cfg.trend.span;
    case TRIGGER:return cfg.trend.watch;
    default:return cfg.opt[SOUND];
    }
}
static bool update(unsigned k,int x,bool commit){
    if(k==LPF || k==V_SPEED){
        if(x<0 || x>(k==LPF?1:3))return false;
        if(commit){
            cfg.v_pref=k==LPF ? (cfg.v_pref&6)|!x : (x<<1)|(cfg.v_pref&1);
            a.focus=0;
            voltage_changed(ticks);
        }
        return true;
    }
    if(k>=TIME_DIV){
        if(x<0 || !wave_option_text(k-TIME_DIV,x))return false;
        return !commit || wave_option_set(k-TIME_DIV,x,ticks);
    }
    if(k>=PLOT){
        TrendConfig p=cfg.trend;
        switch(k){
        case TREND_LPF:p.lpf=x;break;
        case PLOT:p.trace=x;break;
        case AXIS:p.axis=x;break;
        case FIX_MIN:p.low=x;break;
        case FIX_MAX:p.high=x;break;
        case SPAN:p.span=x;break;
        case TRIGGER:p.watch=x;break;
        default:return false;
        }
        if(!trend_sane(&p))return false;
        if(commit){
            if(cfg.trend.lpf!=p.lpf)trend_gap();
            cfg.trend=p;
        }
        return true;
    }
    ToolConfig t=cfg.tools;
    switch(k){
    case LOW:t.low=x;break;
    case HIGH:t.high=x;break;
    case HYST:t.hyst=x;break;
    case DELAY:t.delay=x;break;
    case FIRST:t.first=x;break;
    case FROM:t.start=x;break;
    case TO:t.stop=x;break;
    case REPEAT:t.repeat=x;break;
    case LIMIT:t.limit=x;break;
    case BREAK_DELAY:t.break_delay=x;break;
    case ONCE:t.once=x;break;
    default:
        if(x<0 || x>10)return false;
        if(commit)cfg.opt[SOUND]=x;
        return true;
    }
    if(!tool_sane(&t))return false;
    if(commit)cfg.tools=t;
    return true;
}
static bool voltage(unsigned k){
    return k==LOW || k==HIGH || k==FROM || k==TO || k==HYST || k==FIX_MIN || k==FIX_MAX;
}
static const int increments[]={10,1,100};
void tool_control(unsigned key){
    int by=key==HAL_NEXT?1:key==HAL_PREV?-1:0;
    if(!a.dialog){
        if(key==(HAL_CENTER|LONG_KEY)){
            tool_stop();a.dialog=TOOL_LIST;a.edit_row=0;
            sound_play(FX_SELECT);
        }else if(key==HAL_CENTER){
            if(monitoring())tool_stop();
            else a.run=(ToolRun){.phase=a.page==UI_WATCH?ARMED:SEEK};
            sound_play(monitoring()?FX_ENABLE:FX_DISABLE);
        }
        return;
    }
    unsigned n;
    const uint8_t *list=rows(&n);
    unsigned k=list[a.edit_row];
    if(key==HAL_MENU){
        a.dialog=a.dialog==TOOL_EDIT?TOOL_LIST:NORMAL;
        sound_play(FX_BACK);
    }else if(a.dialog==TOOL_LIST){
        if(by){a.edit_row=(a.edit_row+n+by)%n;sound_play(FX_TICK);}
        if(key==HAL_CENTER){
            if(k==V_STATS){a.dialog=STATS;a.choice=0;}
            else {a.dialog=TOOL_EDIT;a.edit_value=option(k);a.step=k==HYST;}
            sound_play(FX_SELECT);
        }
    }else if(key==HAL_CENTER){
        if(update(k,a.edit_value,true)){
            if(k<TIME_DIV)a.dirty=1;
            a.dialog=TOOL_LIST;
            if(k!=VOLUME)a.run=(ToolRun){0};
            else sound_stop();
            if(a.page==UI_TREND)trend_configure(k==AXIS);
            sound_play(FX_SELECT);
        }else sound_play(FX_LIMIT);
    }else if(key==(HAL_CENTER|LONG_KEY) && voltage(k)){
        a.step=(a.step+1)%SIZE(increments);
        sound_play(FX_MODE);
    }else if(by){
        int step=voltage(k)?increments[a.step]:1;
        int next=a.edit_value+by*step;
        if(k==FIRST || k==REPEAT || k==ONCE || k==LPF || k==RESET_SCOPE)next=!a.edit_value;
        if(k==PLOT)next=(next+TRACE_MODES)%TRACE_MODES;
        if(k==AXIS || k==TRIGGER || k==TREND_LPF)next=(next+3)%3;
        // Cross equal timer thresholds without an unselectable direction.
        if((k==FROM && next==cfg.tools.stop) || (k==TO && next==cfg.tools.start))
            next+=by*step;
        if(update(k,next,false)){
            a.edit_value=next;
            if(k==FIRST || k==REPEAT || k==ONCE)sound_play(next?FX_ENABLE:FX_DISABLE);
            else if(k==PLOT || k==AXIS || k==TRIGGER || k==TREND_LPF)sound_play(FX_MODE);
            else sound_play(by>0?FX_UP:FX_DOWN);
        }else sound_play(FX_LIMIT);
    }
}

/* Formatting and layout input for event pages and trend settings. */
#include "tools_view.inc"
