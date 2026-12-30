// Called only for a complete J1 -> U -> I record, from the foreground.
// No change to DMA timing. ABS and 1X still act in their respective IRQs.
typedef struct {
    uint32_t first,last,fall,started,lost;
    bool tracking,active,falling;
    int16_t value;
} AcWatch;
static AcWatch ac_watch;
static uint32_t ac_epoch;
static uint16_t ac_window;

static unsigned mag16(int v){return v<0 ? (unsigned)-v : (unsigned)v;}

// Maximise the weaker of two same-sign samples, separated by >= 5%.
// A running envelope of the eligible prefix avoids a quadratic search.
static int supported_peak(const uint16_t *p,unsigned n,unsigned ref16){
    unsigned gap=n/20; // 2 for the settled 40, 20 for the fast 400
    int hi=0,lo=0,best=0;
    for(unsigned k=gap;k<n;k++){
        int past=16*(int)p[k-gap]-(int)ref16;
        int now=16*(int)p[k]-(int)ref16;
        if(past>hi)hi=past;
        if(past<lo)lo=past;
        int v=now>hi ? hi : now<lo ? lo : now;
        if(mag16(v)>mag16(best))best=v;
    }
    return best;
}

// Relative to PA2, RMS^2 = mean^2 + sigma^2. The classifier's sigma unit
// is 1/100 ADC code (11/65 mV). Compare without rounding first.
static unsigned total_rms(const AcResult *r){
    int m=r->mean_mv;
    unsigned s=r->rms100;
    uint64_t q=(uint64_t)((int64_t)m*m)*4225u+(uint64_t)s*s*121u;
    unsigned v=(unsigned)(q/4225u);
    unsigned root=0;
    for(unsigned bit=1u<<30;bit;bit>>=2){
        if(v>=root+bit){v-=root+bit;root=(root>>1)+bit;}
        else root>>=1;
    }
    return root>32767 ? 32767 : root;
}

// At least 600 ms of history, with <=120 ms of isolated dips. The 80 mV
// release threshold applies only to a confirmed warning. OPEN clears it.
static int ac_advisory(AcWatch *w,uint32_t now,unsigned rms){
    uint32_t dt=now-w->last;
    if(dt>GAP_MS)*w=(AcWatch){0};
    w->last=now;
    if(w->active){
        if(rms>=80){
            w->falling=false;
            w->value=rms;
        }else{
            if(!w->falling)w->fall=now;
            w->falling=true;
            if(now-w->fall>=RELEASE_MS && now-w->started>=HOLD_MS){
                *w=(AcWatch){0};
                return 0;
            }
        }
        return w->value;
    }
    if(!w->tracking){
        if(rms>=100){
            w->tracking=true;
            w->first=now;
            w->lost=0;
        }
    }else if(rms<100){
        w->lost+=dt;
        if(w->lost>FAST_MS/5)w->tracking=false;
    }else if(now-w->first>=FAST_MS){
        w->active=true;
        w->started=now;
        w->value=rms;
        return rms;
    }
    return 0;
}

// Return the signed peak in sixteenths of an ADC code. The arrays overlap:
// never count one physical sample once from each array.
static __attribute__((noinline)) int ac_cutoff(const uint16_t *j,const uint16_t *fast,
                                                const AcResult *r,unsigned ref16){
    if((r->flags&(AC_DETECTED|AC_CONTACT))!=(AC_DETECTED|AC_CONTACT))return 0;
    int v=supported_peak(j,fast?40:400,ref16);
    if(fast){
        int w=supported_peak(fast,400,ref16);
        if(mag16(w)>mag16(v))v=w;
    }
    return mag16(v)*55u>=guard_mv*52u ? v : 0;
}
static __attribute__((noinline)) bool guard_ac_complete(Frame *f,AcCapture *ac,uint32_t epoch,uint32_t stamp){
    bool low=plan.fi<3,open=f->guard.flags&1u;
    const uint16_t *p=f->data[2];
    AcResult *r=&ac->result;
    int peak=open ? 0 : ac_cutoff(p+(low?QUIET_BEGIN:0),low?ac->fast:NULL,r,guard_ref16);
    unsigned rms=(r->flags&(AC_DETECTED|AC_CONTACT))==(AC_DETECTED|AC_CONTACT)?total_rms(r):0;
    int warning=open ? 0 : ac_advisory(&ac_watch,stamp,rms);
    int delta=peak ? guard_delta(p) : 0;
    // A newer completion, restart, invalid pair or an IRQ trip wins.
    uint32_t pm=mask_irq();
    bool valid=run_state==AC && !guard_latch && guard_mv && epoch==mail.epoch &&
               f->guard.windows==guard_stats.windows && ticks-stamp<=GAP_MS;
    if(!valid || open){
        detector.valid=0;
        ac_watch=(AcWatch){0};
        ac_warning_mv=0;
    }else if(peak){
        guard_trip(p,delta,guard_mv,peak,r->flags,f);
        valid=false;
    }else{
        if(warning && !ac_warning_mv)++ac_warnings;
        ac_warning_mv=warning;
    }
    unmask_irq(pm);
    return valid;
}
