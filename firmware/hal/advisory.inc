// Included by acquire.c. Low rates use the single late J1 aperture.
// Only the foreground sorts samples. Trips do not wait for advisory timing.
enum { GAP_MS=150, FAST_MS=600, SLOW_MS=1200,
       HOLD_MS=600, RELEASE_MS=300, HISTORY=64 };
extern volatile uint32_t ticks;
static int onset(void){return 1000;} // 0.1 mV units: 100 mV on, below 80 mV off
static volatile int16_t guard_warning_mv;
typedef struct { uint16_t at; int16_t mv; } TimedMv;
static volatile int16_t ac_warning_mv;
static struct {
    _Alignas(4) uint16_t data[2][400];
    uint32_t at;
    volatile bool opening;
    volatile uint32_t epoch;
    volatile uint8_t slot,pending;
} mail;
typedef struct {
    uint32_t epoch,last,started,below_since;
    TimedMv samples[HISTORY]; // newest first, absolute tenths of a mV
    bool falling;
    int sign;
    unsigned count;
} DcWatch;
static DcWatch watch_dc;
bool hal_guard_open(void){return mail.opening;}
bool hal_guard_ac(void){return !mail.opening && ac_warning_mv!=0;}
int hal_guard_warning(void){
    if(mail.opening)return 0;
    int rms=ac_warning_mv;
    return rms ? rms : guard_warning_mv;
}
static void warning_clear(void){
    ++mail.epoch;
    mail.pending=0;
    mail.opening=false;
    guard_warning_mv=0;
    ac_warning_mv=0;
}
static void advisory_queue(const uint16_t *samples,bool opening){
    uint32_t now=ticks;
    // A missed foreground deadline breaks continuity.
    if(mail.pending)warning_clear();
    if(opening){
        ++mail.epoch;
        guard_warning_mv=ac_warning_mv=0;
    }
    mail.opening=opening;
    copy_block(mail.data[mail.slot],samples);
    mail.at=now;
    __asm volatile("dmb" ::: "memory");
    mail.pending=1;
}

static int magnitude(int x){return x<0?-x:x;}
static int mid3(int x,int y,int z){
    if(x>y){int t=x;x=y;y=t;}
    return z<x?x:z<y?z:y;
}
static int median(int16_t *v,unsigned n){
    for(unsigned i=1;i<n;i++){
        int t=v[i];
        unsigned j=i;
        while(j && v[j-1]>t){v[j]=v[j-1];--j;}
        v[j]=t;
    }
    return (v[n/2]+v[(n-1)/2]+1)/2;
}
static int median3(DcWatch *s,unsigned i){
    const TimedMv *v=s->samples+i;
    return mid3(v[0].mv,v[1].mv,v[2].mv);
}
static unsigned window(DcWatch *s,uint32_t now,unsigned duration){
    for(unsigned i=0;i<s->count;i++)
        if((uint16_t)(now-s->samples[i].at)>=duration)return i+1;
    return 0;
}
// Keep the longer observation on AC-dominated windows, at the same DC floor.
static bool plateau(DcWatch *s,unsigned n){
    if(n<9)return false;
    const TimedMv *v=s->samples;
    if(v[0].mv<onset())return false;
    int16_t buf[HISTORY];
    unsigned above=0;
    for(unsigned i=0;i<n;i++){
        buf[i]=v[i].mv;
        if(buf[i]>=onset())++above;
    }
    if(5*above<4*n)return false;
    int center=median(buf,n);
    int tol=center/4;
    if(buf[n-2]-buf[1]>2*tol)return false;
    int early=median3(s,n-3),late=median3(s,0);
    if(early<onset() || late<onset() || magnitude(early-late)>tol)return false;
    for(unsigned i=0;i<n;i++)buf[i]=magnitude(v[i].mv-center);
    if(median(buf,n)>tol)return false;
    if(early-late>=169){
        for(unsigned i=3;i<n-3;i++)buf[i-3]=v[i].mv;
        int middle=median(buf,n-6);
        if(early>middle && middle>late)return false;
    }
    return true;
}

static int qualify(DcWatch *s,uint32_t now,int raw,int carrier,bool coherent,int previous){
    int sign=raw<0?-1:1,mag=magnitude(raw);
    bool usable=coherent && mag && mag<10*guard_mv;
    if(now-s->last>GAP_MS){
        previous=0;
        s->count=0;
    }
    s->last=now;
    if(previous){
        // Keep the last confirmed value during the grace period. Raw
        // IRQ trip decisions are never debounced here.
        if(!usable || sign!=s->sign || mag<onset()-200){
            if(!s->falling)s->below_since=now;
            s->falling=true;
            if(now-s->started<HOLD_MS || now-s->below_since<RELEASE_MS)
                return previous;
            s->count=0;
            return 0;
        }
        s->falling=false;
    }else{
        if(!usable || s->sign!=sign)s->count=0;
        if(!usable || (!s->count && mag<onset()))return 0;
        s->sign=sign;
    }
    TimedMv *v=s->samples;
    if(s->count<HISTORY)++s->count;
    for(unsigned i=s->count-1;i;i--)v[i]=v[i-1];
    v[0]=(TimedMv){now,mag};
    if(!previous){
        if(!plateau(s,window(s,now,carrier>mag ? SLOW_MS : FAST_MS)))return 0;
        s->started=now;
        s->falling=false;
    }
    return sign*((median3(s,0)+5)/10);
}

// Short low-rate aperture: a synchronous ramp can have a large mean
// even when it passes through PA2. Reject a monotonic sign crossing in
// quarter means for the advisory only. Preserve the raw display and PK.
static bool crosses_reference(const uint16_t *p,int ref){
    int q[4]={0};
    for(unsigned k=0;k<4;k++){
        for(unsigned j=0;j<QUIET_LEN/4;j++)q[k]+=*p++;
        q[k]=16*q[k]-ref*(QUIET_LEN/4);
    }
    return (q[0]>0 && q[3]<=0 && q[0]>=q[1] && q[1]>=q[2] && q[2]>=q[3]) ||
           (q[0]<0 && q[3]>=0 && q[0]<=q[1] && q[1]<=q[2] && q[2]<=q[3]);
}

void hal_guard_poll(void){
    if(!mail.pending)return;
    uint32_t pm=mask_irq();
    if(!mail.pending){unmask_irq(pm);return;}
    const uint16_t *block=mail.data[mail.slot];
    mail.slot^=1;
    mail.pending=0;
    uint32_t epoch=mail.epoch,now=mail.at;
    bool opening=mail.opening;
    int ref=guard_ref16;
    unmask_irq(pm);
    if(watch_dc.epoch!=epoch){
        watch_dc.count=0;
        watch_dc.epoch=epoch;
    }
    // Ignore the settling region at the beginning of J1.
    // Use only the late aperture and its settled pre-segment.
    // At high rates the supplied block is already completely quiet.
    bool low=plan.fi<3;
    int n=low ? QUIET_LEN : plan.fi==4 ? 40 : 200;
    int len=low ? QUIET_LEN : 400;
    const uint16_t *start=block+(low ? QUIET_BEGIN : 0);
    int a=0,b=0,prior=0,lo=4095,hi=0;
    for(const uint16_t *p=start;p<start+len;p+=n){
        for(int i=0;i<n/4;i++){
            a+=p[i]+p[i+n/2];
            b+=p[i+n/4]+p[i+3*n/4];
        }
    }
    if(low){
        for(int i=1;i<=QUIET_PRE;i++)prior+=(QUIET_LEN/2/QUIET_PRE)*start[-i];
    }else{
        const uint16_t *prev=block+400-2*n;
        for(int i=n/4;i<n/2;i++)prior+=prev[i]+prev[i+n/2];
    }
    const uint16_t *last=start+len-n;
    for(int i=0;i<n;i++){
        if(last[i]<lo)lo=last[i];
        if(last[i]>hi)hi=last[i];
    }
    a=16*a-ref*(len/2);
    b=16*b-ref*(len/2);
    prior=16*prior-ref*(n/2);
    int sign=a+b<0?-1:1,scale=52*len;
    // Truncate at 0.1 mV for threshold tests. Round only once on display.
    int raw=sign*(magnitude(a+b)*55/(scale/10));
    int carrier=((hi-lo)*1100+6)/13;
    // Both halves must carry the sign. Zero on one side also disqualifies
    // a repeated isolated quadrant impulse.
    bool coherent=sign*a>0 && sign*b>0 && sign*prior*220> -50*52*n;
    if(low && crosses_reference(start,ref))coherent=false;
    int warning=0;
    if(opening){
        watch_dc.count=0;
        watch_dc.falling=false;
    }else{
        warning=qualify(&watch_dc,now,raw,carrier,coherent,guard_warning_mv);
    }
    // Never resurrect an advisory invalidated by an IRQ while sorting.
    pm=mask_irq();
    if(epoch==mail.epoch){
        guard_warning_mv=warning;
    }
    unmask_irq(pm);
}
