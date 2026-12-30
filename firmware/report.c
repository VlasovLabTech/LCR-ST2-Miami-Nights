#include "app.h"
#include <math.h>

static uint8_t report_state(void){
    return a.held | (a.zero<<1) | (a.external<<2) | (a.charging<<3) |
           (a.right<<4) | ((a.sleeping || a.blank)<<5) |
           (link_host()<<6) | (a.sleeping<<7);
}

static void sorting_report(Report *report,bool valid){
    // Use the committed nominal, even while a new one is being edited.
    report->d=stored_nominal(cfg.sort-1);
    report->q=tolerance();
    report->count=a.total;
    if(!valid)return;
    if(!a.sort.decided)report->flags|=REPORT_SORT_WAIT;
    else report->flags|=a.sort.passed ? REPORT_SORT_PASS : REPORT_SORT_FAIL;
}

void app_publish(uint32_t now){
    const MeterResult *v=&a.live;
    Tune tune=app_tune();
    unsigned mode=app_mode();
    bool valid=reading() && valid_result();
    bool dc=mode==M_V;
    bool diode=v->mode==M_D;
    Report p={
        .seq=a.seq,
        .ms=now,
        .count=a.n,
        .page=a.page,
        .selected=mode,
        .detected=v->mode,
        .status=reading() ? v->status : M_BUSY,
        .fi=dc ? 255 : tune.fi,
        .level=dc ? 255 : tune.level,
        .speed=a.page==UI_SWEEP ? M_FAST : active_speed(),
        .method=active_method(),
        .reverse=valid && (dc ? app_value()<0 : v->reverse),
        .state=report_state(),
        .flags=v->flags,
        .battery=a.mv,
        .unit=diode ? M_V : v->mode,
        .calibration=a.source,
        .value=valid ? app_value() : NAN,
        .min=a.n ? a.min : NAN,
        .max=a.n ? a.max : NAN,
        .r=diode ? v->ifwd : v->r,
        .x=diode ? v->irev : v->x,
        .z=diode ? v->vrev : v->z,
        .d=v->d,
        .q=v->q
    };
    if(a.vl.active)p.flags|=REPORT_VL_ACTIVE;
    if(a.page==UI_SORT)sorting_report(&p,valid);
    if(tool_page())tool_report(&p);
    if(a.page==UI_TREND)trend_report(&p);
    if(a.page==UI_SCOPE)wave_report(&p);
    if(a.page==UI_VOLT && voltage_raw())p.x=-1.f;
    // The impedance fields are unused on a latched LIMIT. A negative
    // threshold tags this diagnostic, never a measurement or statistic.
    if(a.page==UI_LCR && a.held && p.status==M_LIMIT){
        const GuardTrace *g=hal_guard_trace();
        if(g){
            float scale=220.f/(13.f*16.f*(g->fi==4 ? 40.f : 200.f));
            p.fi=g->fi;
            p.level=g->level;
            p.r=-(float)g->mv;
            p.x=g->ref16/16.f;
            p.z=p.d=0; // reserved ST2B slots, always a single J1 sample
            p.q=g->ac_peak16 ? g->ac_peak16*(55.f/52.f) : g->delta*scale;
        }
    }
    link_publish(&p);
}
