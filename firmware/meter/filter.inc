/* Two-pole adaptive filter. A scalar channel never borrows history from
 * another quantity. The channel bank changes epoch as a single unit. */
static float median3(float a,float b,float c){
    if(a>b){float t=a;a=b;b=t;}
    return c<a?a:c>b?b:c;
}

static void filter_lcr(MeterResult *r,uint32_t now){
    Filter *f=&m.filter;
    float *field[]={&r->value,&r->r,&r->c,&r->l,&r->z,&r->x,&r->d,&r->q,
                    &r->theta,&r->rs,&r->rp,&r->ls,&r->lp,&r->cs,&r->cp};
    _Static_assert(sizeof field/sizeof *field==sizeof f->c/sizeof *f->c,"channels");
    unsigned n=sizeof field/sizeof *field;
    unsigned key=r->mode|((unsigned)(r->flags&(M_VL_RESULT|M_EST|M_PARALLEL))<<8);
    float prev=f->c[0].prev;
    float floor=r->mode==M_C?5e-12f:r->mode==M_L?10e-9f:.02f;
    /* Require both a significant relative change and an absolute margin.
       Tiny signed fluctuations around a short must not reset the poles. */
    unsigned dt=now-f->last;
    if(f->count && (key!=f->key || dt>1000 ||
       fabsf(r->raw-prev)>floor+.18f*fabsf(prev)))f->count=0;
    if(!f->count){
        f->start=now;f->key=key;
        r->flags|=M_NEW;
    }
    int fast=m.speed==M_FAST || now-f->start<1000;
    if(!fast)r->flags|=M_SMOOTH;
    float tau=fast?(m.speed==M_FAST?60.f:120.f):(m.speed==M_PRECISION?1500.f:750.f);
    /* Update interval of 24 x 4.2 ms. */
    float alpha=!f->count?1.f:dt>=98 && dt<=104 && m.speed==M_ADAPTIVE?
                (fast?.56828948f:.12575970f):1.f-expf(-(float)(dt?dt:1)/tau);
    for(unsigned k=0;k<n;k++){
        Channel *c=f->c+k;
        float x=*field[k];
        if(!f->count)c->a=c->b=x;
        else if(m.speed==M_FAST)c->b+=alpha*(x-c->b);
        else if(fast){
            if(f->count>=2){
                float v=median3(c->older,c->prev,x);
                if(f->count==2)c->b=v;
                else c->b+=alpha*(v-c->b);
            }
            c->a=c->b;
        }else{
            c->a+=alpha*(x-c->a);
            c->b+=alpha*(c->a-c->b);
        }
        c->older=c->prev;c->prev=x;
        *field[k]=c->b;
    }
    if(f->count<3)++f->count;
    f->last=now;
}

/* Numeric DC readout only. TREND, WATCH and TIMER still observe r->raw.
 * The first channel belongs exclusively to DC between meter_start calls.
 * A sustained small step must also be able to leave quiet smoothing. */
static void filter_voltage(MeterResult *r,uint32_t now){
    Filter *f=&m.filter;
    Channel *c=&f->c[0];
    const float x=r->raw;
    const uint32_t dt=now-f->last;
    const float step=fabsf(x-c->prev);
    const bool reversed=(x<0)!=(c->prev<0) && step>.030f;
    if(!f->count || dt>=250 || reversed || step>.030f+.18f*fabsf(c->prev)){
        c->older=c->prev=c->b=x;
        f->count=1;
        f->start=now;
        r->flags|=M_NEW;
    }else{
        const bool fast=m.speed==M_FAST;
        const bool precise=m.speed==M_PRECISION;
        const float target=fast?x:median3(c->older,c->prev,x);
        if(fabsf(target-c->b)>.020f)f->start=now;
        const bool quiet=!fast && now-f->start>=1000;
        if(quiet)r->flags|=M_SMOOTH;
        const float tau=fast?20.f:precise?(quiet?400.f:90.f):(quiet?160.f:40.f);
        const float alpha=1.f-expf(-(float)(dt?dt:1)/tau);
        c->b+=alpha*(target-c->b);
        c->older=c->prev;
        c->prev=x;
    }
    f->last=m.last=now;
    m.busy=0;
    r->value=c->b;
}

static const MeterResult *voltage_readout(float volts,uint32_t ms,bool raw){
    if(m.mode!=M_V)return NULL;
    MeterResult *r=&m.out;
    float v=volts*(cal?cal->dc:1.f);
    *r=(MeterResult){.mode=M_V,.status=M_LIMIT};
    if(!(fabsf(v)<=30.f)){reset_filter();return r;}
    r->status=M_OK;r->value=r->raw=v;r->uncal=volts;
    if(raw){reset_filter();m.last=ms;m.busy=0;}
    else filter_voltage(r,ms);
    r->reverse=r->value<0;
    return r;
}

const MeterResult *meter_voltage(float volts,uint32_t ms){
    return voltage_readout(volts,ms,false);
}
const MeterResult *meter_voltage_raw(float volts,uint32_t ms){
    return voltage_readout(volts,ms,true);
}

/* A busy notification means a missed/rejected conversion, never "no DMA
 * yet". One short gap can retain completed data, two force a fresh epoch. */
void meter_busy(uint32_t ms){
    // Dropped DMA pairs break a run of range candidates, independently
    // of whether the output filter can bridge one short gap.
    m.range_count=m.overload=0;
    if(m.mode==M_D){
        vf_reset();
        if(ms-m.last>=250 || m.busy)diode_start();
        else m.busy=1;
    }else if(m.busy || ms-m.last>=250)reset_filter();
    else m.busy=1;
}
