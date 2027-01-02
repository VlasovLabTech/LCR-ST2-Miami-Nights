#include "app.h"
#include "scope.h"
#include <math.h>

enum { CAPTURE_TIMEOUT_MS=500, SWEEP_SETTLE_MS=280, TOOL_GAP_MS=40 };

bool measuring(void){
    if(hal_guard_status())return false;
    if(a.held || a.sleeping || a.low>=3 || a.off)return false;
    return reading() || a.dialog==CAL_RUN;
}

unsigned app_mode(void){
    if(a.dialog==CAL_RUN)return a.point==CAL_DC ? M_V : M_R;
    switch(a.page){
        case UI_SWEEP: return cfg.sweep;
        case UI_SORT: return cfg.sort;
        case UI_CONTACT: return M_R;
        case UI_SCOPE: case UI_VOLT: case UI_WATCH: case UI_TIMER: case UI_TREND: return M_V;
        default: return a.mode;
    }
}

Tune app_tune(void){
    if(a.dialog==CAL_RUN)return (Tune){a.cal_rows%5,a.cal_rows/5,0,0};
    if(a.page==UI_SWEEP)return (Tune){a.row,cfg.level,0,0};
    if(a.page==UI_CONTACT)return (Tune){cfg.tools.contact_slow?2:3,1,0,0};
    unsigned mode=app_mode();
    if(mode>=M_D)return (Tune){2,mode==M_D && (a.live.flags&M_CONT)?1:0,0,0};
    Tune t=cfg.tune[mode];
    if(a.remote.token){
        t.fi=a.remote.fi;
        t.level=a.remote.level;
    }else if(a.vl.active && a.page==UI_LCR && mode==M_L){
        // Override only the live plan. Keep the two auxiliary fields and
        // the saved FN frequency and level intact for release or range exit.
        t.fi=VL_FI;
        t.level=VL_LEVEL;
    }
    return t;
}

float app_value(void){
    bool relative=a.zero && a.stats_mode==a.live.mode;
    return a.live.value-(relative ? a.offset : 0);
}

bool valid_result(void){
    unsigned status=a.live.status;
    return (status==M_OK || status==M_ADJ || status==M_MEM) && isfinite(a.live.value);
}

static bool apply_plan(void){
    if(a.page==UI_CONTACT && a.dialog!=CAL_RUN && meter_plan()->fi==3){
        MeterPlan p=*meter_plan();
        p.side=CONTACT_FAST;
        return hal_plan(&p);
    }
    if(a.page==UI_LCR && a.dialog!=CAL_RUN && app_mode()<=M_L){
        // Only tag the HAL copy. VL, H1 and remote settings use the original plan.
        MeterPlan p=*meter_plan();
        if(p.wave==M_SINE && !p.side)p.side=LCR_PAIRED;
        return hal_plan(&p);
    }
    if(a.page==UI_WATCH || a.page==UI_TIMER || a.page==UI_TREND ||
       (a.page==UI_VOLT && voltage_raw() && a.dialog!=CAL_RUN)){
        MeterPlan p=*meter_plan();
        p.side=M_DC_EVENT;
        return hal_plan(&p);
    }
    return hal_plan(meter_plan());
}

static void acquisition_gap(void){
    tool_gap();
    sort_gap();
    vl_gap();
}

static void start_capture(uint32_t now){
    hal_stop();
    a.subdued=false;
    hal_guard_set(cfg.dc_guard && a.page==UI_LCR && a.mode<=M_L && a.dialog!=CAL_RUN);
    Acquisition *acq=&a.acquisition;
    acq->capture_at=now;
    acq->last_pair=now;
    acq->last_result=now;
    acq->have_pair=false;
    a.cal_n=0;
    a.sum=0;
    a.sum_aux=0;
    sort_gap();
    vl_gap();
    if(!measuring())return;
    if(a.page==UI_SCOPE){wave_begin(now);return;}

    Tune t=app_tune();
    bool fast=a.dialog==CAL_RUN || a.page==UI_SWEEP;
    unsigned method=a.vl.active ? M_VLASOV : M_FNIRSI;
    meter_start(app_mode(),t.fi,t.level,method,fast ? M_FAST : active_speed());
    if(remote_fixed()){
        a.vl.active=true;
        meter_fixed_iq(a.remote.gu,a.remote.gi,a.remote.kind==REMOTE_HYB);
    }
    if(a.page==UI_LCR && a.dialog!=CAL_RUN && (a.mode==M_R || a.mode==M_L))
        meter_enable_manual();
    if(a.page==UI_SWEEP)meter_enable_sweep();
    if(!apply_plan())a.live.status=M_BUSY;
    acq->misses=hal_misses();
}

void measure_start(uint32_t now){
    a.acquisition.operation_at=now;
    start_capture(now);
}

static void next_row(uint32_t now){
    a.rows[a.row]=a.live;
    a.row_ready[a.row]=1;
    app_publish(now);
    a.row=(a.row+1)%5;
    a.live=(MeterResult){.mode=cfg.sweep};
    measure_start(now);
    a.refresh=1;
}

static void statistics(const MeterResult *v){
    if(a.stats_mode!=v->mode){
        a.n=0;
        a.zero=0;
        a.stats_mode=v->mode;
    }
    if((v->flags&M_NEW) && v->mode!=M_V)a.n=0;
    float value=a.page==UI_TREND?v->raw:app_value();
    if(!a.n || value<a.min)a.min=value;
    if(!a.n || value>a.max)a.max=value;
    if(a.n!=UINT32_MAX)++a.n;
}

// Manual results that survive OPEN qualification can still be doubtful.
// The signed, filtered phase precedes the absolute value used by Ls/Cs.
static bool doubtful(const MeterResult *v){
    if(a.page!=UI_LCR || a.mode<M_R || a.mode>M_L ||
       v->mode!=a.mode || v->status!=M_OK)return false;
    bool dim=a.subdued && a.live.status==M_OK && a.live.mode==v->mode;
    if(!isfinite(v->theta))return true;
    if(a.mode==M_R){
        // A residual on a short can have arbitrary phase. Use the same
        // absolute floor as the resistance display filter.
        if(v->z<.02f)return false;
        return fabsf(v->theta)>=(dim ? 35.f : 45.f);
    }
    float angle=a.mode==M_L ? v->theta : -v->theta;
    if(angle<=(dim ? 8.f : 5.f))return true;
    if(a.mode==M_C){
        // A barely open capacitive input can have a convincing phase.
        // Compare uncorrected Z with the active calibration row's ceiling.
        Tune t=app_tune();
        float ceiling=meter_open_ceiling(t.fi,t.level);
        return v->uncal >= ceiling*(dim ? .65f : .75f);
    }
    return false;
}

void app_accept(const MeterResult *v,uint32_t now){
    if(!measuring() || !v)return;
    if(a.dialog==CAL_RUN){
        cal_feed(v,now);
        return;
    }
    a.acquisition.last_result=now;
    // Keep an OPEN between two USB reports from disappearing on recontact.
    // The guard remains armed across frequency and gain changes.
    if(a.remote.guard){
        if(v->status==M_OK)a.remote.contact=true;
        if(a.remote.contact && v->status==M_OPEN){
            remote_release(now);
            return;
        }
    }
    if(vl_consume(v,now))return;
    if(a.page==UI_SORT && sort_consume(v,now))return;

    a.subdued=doubtful(v);
    a.live=*v;
    // Consume the event here, even if the next frame arrives before a
    // keyboard scan. The carrier owns its lifetime independently of live.
    if(a.page==UI_LCR && a.mode==M_D && a.dialog==NORMAL){
        if(v->flags&M_BEEP)sound_continuity(true);
        else if(v->status==M_OPEN)sound_continuity_open();
    }
    ++a.seq;
    if(a.page==UI_TREND)trend_sample(&a.live,now);
    if(tool_page())tool_sample(v,now);
    if(app_mode()==M_D && v->status==M_OK)a.acquisition.last_good_d=now;
    if(a.page==UI_SWEEP){
        if(v->status!=M_BUSY && elapsed(now,a.acquisition.operation_at,SWEEP_SETTLE_MS))
            next_row(now);
        return;
    }
    if(v->status==M_OK && isfinite(v->value))statistics(v);
}

static void invalidate_reading(unsigned flags){
    if(a.live.status!=M_BUSY || a.live.flags!=flags)++a.seq;
    a.live=(MeterResult){.mode=app_mode(),.status=M_BUSY,.flags=flags};
}

static bool operation_timed_out(uint32_t now){
    uint32_t start=a.acquisition.operation_at;
    if(a.dialog==CAL_RUN && elapsed(now,start,CAL_TIMEOUT_MS)){
        cal_finish(false);
        return true;
    }
    if(a.page==UI_SWEEP && elapsed(now,start,SWEEP_TIMEOUT_MS)){
        invalidate_reading(M_STALE);
        next_row(now);
        return true;
    }
    return false;
}

static void check_freshness(uint32_t now){
    Acquisition *acq=&a.acquisition;
    bool stale=elapsed(now,acq->last_result,meter_result_timeout());
    if(app_mode()==M_D && a.live.status==M_ADJ && elapsed(now,acq->last_good_d,201))
        stale=true;
    if(!stale)return;
    // Keep an explicit gap even when DMA continues to deliver pairs.
    // A group discarded by AGC is not a new resistance measurement.
    acq->last_result=now;
    invalidate_reading(M_STALE);
    acquisition_gap();
}

static void no_new_frame(uint32_t now){
    if(!elapsed(now,a.acquisition.last_pair,CAPTURE_TIMEOUT_MS))return;
    acquisition_gap();
    invalidate_reading(M_STALE);
    // Recover the hardware only. The row/calibration deadline is immutable.
    start_capture(now);
}

/* Both the foreground loop and the scanline callback pump this consumer.
 * IRQs publish complete frames, never touching UI or measurement state. */
void app_acquire(uint32_t now){
    if(hal_guard_status()){
        if(a.remote.token)remote_release(now);
        if(!a.guard_alerted){
            a.guard_alerted=true;
            hal_stop();
            scope_cancel();
            a.held=1;
            a.dialog=NORMAL;
            a.focus=0;
            a.idle=now;
            a.notice=NOTICE_NONE;
            a.blank=a.sleeping=0;
            if(hal_guard_status()==DC_TRIP)sound_guard(true);
            a.live=(MeterResult){.mode=a.mode,.status=M_LIMIT};
            a.n=0;
            a.zero=0;
            a.refresh=1;
            ++a.seq;
            app_publish(now);
        }
        return;
    }
    hal_guard_poll();
    if(!measuring() || operation_timed_out(now))return;
    if(a.page==UI_SCOPE){wave_poll(now);return;}
    check_freshness(now);

    Acquisition *acq=&a.acquisition;
    HalSample raw;
    if(!hal_read(&raw) || (acq->have_pair && raw.seq==acq->sequence)){
        if(!hal_guard_status())no_new_frame(now);
        return;
    }
    if(tool_page() && acq->have_pair && elapsed(now,acq->last_pair,TOOL_GAP_MS))tool_gap();
    uint32_t lost=hal_misses();
    if(lost!=acq->misses){
        meter_busy(now);
        acquisition_gap();
        acq->misses=lost;
    }
    acq->have_pair=true;
    acq->sequence=raw.seq;
    acq->last_pair=now;

    const MeterResult *result;
    // Trend owns its own display filter. Never cascade the Voltage response.
    if((a.page==UI_TREND || (a.page==UI_VOLT && voltage_raw())) && a.dialog!=CAL_RUN)
        result=meter_voltage_raw(raw.volts,now);
    else if(app_mode()==M_V)result=meter_voltage(raw.volts,now);
    else if(a.page==UI_CONTACT)result=meter_contact(raw.u,raw.i,
        (cfg.tools.contact_options&CONTACT_RETURN) && a.run.phase==ARMED &&
        !a.run.pending && !a.run.uncertain);
    else result=meter_feed(raw.u,raw.i,raw.j1,now);
    if(!apply_plan()){
        invalidate_reading(0);
        meter_busy(now);
        acquisition_gap();
        return;
    }
    app_accept(result,now);
}
