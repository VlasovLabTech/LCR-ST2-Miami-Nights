#include "app.h"
#include <math.h>

/* Local FN classifies at the user's settings. A confirmed small L takes
 * the fitted HYB plan until release or range exit. PC plans stay explicit. */
static const float enter_h=1.05e-6f;
static const float leave_h=1.25e-6f;
enum { NO_EVIDENCE, SMALL_L, LARGE_L, RELEASE };
enum { CONFIRM_MS=80, RELEASE_MS=60 };

void vl_gap(void){
    a.vl.evidence=NO_EVIDENCE;
}

static bool confirmed(unsigned evidence,uint32_t now){
    if(a.vl.evidence!=evidence){
        a.vl.evidence=evidence;
        a.vl.since=now;
        return false;
    }
    return elapsed(now,a.vl.since,evidence==RELEASE ? RELEASE_MS : CONFIRM_MS);
}

static void switch_profile(bool active,bool wait_release,uint32_t now){
    a.vl=(VlSession){.active=active,.wait_release=wait_release};
    a.focus=0;
    a.n=0;
    a.zero=0;
    a.offset=0;
    a.live=(MeterResult){.mode=M_L,.status=M_BUSY};
    ++a.seq;
    a.refresh=1;
    measure_start(now);
}

/* True means that this result belongs to a transition, not the readout.
 * Compare unfiltered group values before ZERO. A noisy single group must
 * never change the drive, even in Fast mode. */
bool vl_consume(const MeterResult *v,uint32_t now){
    if(a.page!=UI_LCR || a.mode!=M_L || active_method()!=M_VLASOV || remote_fixed())return false;
    bool valid=v->mode==M_L && v->status==M_OK && isfinite(v->raw);
    if(!a.vl.active){
        if(v->status==M_OPEN || (valid && fabsf(v->raw)>=leave_h))
            a.vl.wait_release=false;
        if(!valid || a.vl.wait_release || (v->flags&M_PARALLEL) || fabsf(v->raw)>enter_h){
            vl_gap();
            return false;
        }
        if(confirmed(SMALL_L,now))switch_profile(true,false,now);
        else a.live=(MeterResult){.mode=M_L,.status=M_BUSY};
        return true;
    }

    if(v->status==M_OK && (!valid || !(v->flags&M_HYB))){
        // Never publish a stock result under the VL indicator.
        vl_gap();
        a.live=(MeterResult){.mode=M_L,.status=M_BUSY};
        return true;
    }
    if(v->status==M_OPEN){
        if(confirmed(RELEASE,now)){
            switch_profile(false,false,now);
            a.live.status=M_OPEN;
            return true;
        }
        return false;
    }
    if(v->vl_reason==VL_RANGE || (valid && fabsf(v->raw)>=leave_h) ||
       (!a.remote.token && v->status==M_LIMIT)){
        // Do not repeatedly enter if the user's frequency substantially
        // underestimates the same large part. Re-arm on OPEN or a large FN.
        if(confirmed(LARGE_L,now))switch_profile(false,true,now);
        else a.live=(MeterResult){.mode=M_L,.status=M_BUSY};
        return true;
    }
    vl_gap();
    return false;
}
