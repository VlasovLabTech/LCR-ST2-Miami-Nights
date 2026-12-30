#include "ac_watch.h"

// Integer arithmetic on unscaled 12-bit samples. No writes to the guard,
// threshold counters, DAC, front end, settings, UI, or sound state.
void ac_accumulate(AcMom *a,const uint16_t *p,unsigned n){
    uint32_t q=0;
    int s=0,lo=a->n?a->lo:4095,hi=a->hi;
    for(unsigned k=0;k<n;k++){
        int x=p[k],y=x-2048;
        s+=y;
        q+=(uint32_t)(y*y); // at most 480 terms per call
        if(x<lo)lo=x;
        if(x>hi)hi=x;
    }
    a->sum+=s;a->energy+=q;a->n+=n;a->lo=lo;a->hi=hi;
}
static unsigned root(uint32_t x){
    unsigned z=0;
    for(unsigned bit=1u<<30;bit;bit>>=2){
        if(x>=z+bit){x-=z+bit; z=(z>>1)+bit;}
        else z>>=1;
    }
    return z;
}
static uint32_t power(int s,uint32_t q){
    // One truncation. Rounding s*s/40 first can turn sub-code noise
    // into an extra ADC count right at an integer RMS boundary.
    return (uint32_t)(((int64_t)40*q-(int64_t)s*s)/1600);
}
// Compare the same channel at T and T/2. Remove each residual's own DC.
// No assumption of simultaneous U and I. The 40 phases are staggered
// for T=200 so strides do not form another uniform /5 decimator.
static void measure(const uint16_t *p,unsigned t,unsigned g,uint32_t *rms,uint32_t *err){
    int s=0,d=0,h=0;
    uint32_t q=0,e=0,b=0;
    for(unsigned k=0;k<40;k++){
        unsigned ix=t==40?200+k:5*k+(k%4);
        int a=p[ix]-2048,y=a+2048-p[ix+t],z=a+p[ix+t/2]-2048;
        s+=a;d+=y;h+=z;
        q+=a*a;e+=y*y;b+=z*z;
    }
    uint32_t u=power(d,e),v=power(h,b);
    *rms=root(power(s,q))/g;
    *err=root(u>v?u:v)/g;
}
void __attribute__((noinline)) ac_observe(const AcInput *x,AcState *s,AcResult *r){
    const unsigned tenths[4]={10,6,3,1};
    unsigned v=tenths[x->level],t=x->fi==4?40:200;
    *r=(AcResult){0};
    measure(x->u,t,x->gu,&r->u_rms,&r->u_error);
    measure(x->i,t,x->gi,&r->i_rms,&r->i_error);
    if(!x->n){r->flags=AC_NO_J;s->valid=0;return;}
    AcMom temp={0};
    const AcMom *a=x->burst;
    if(!a || !a->n){
        ac_accumulate(&temp,x->j,x->n);
        a=&temp;
    }else r->flags|=AC_WIDE;
    const unsigned n=a->n;
    int32_t delta=a->sum*16+((2048*16)-(int)x->ref16)*(int)n;
    int mv=(int)((int64_t)delta*55/(52*(int)n));
    uint64_t var=a->energy*n-(uint64_t)((int64_t)a->sum*a->sum);
    // Saturation only affects diagnostic display above 650 ADC codes RMS.
    uint64_t scaled=var*10000/((uint64_t)n*n);
    r->rms100=root(scaled>UINT32_MAX?UINT32_MAX:(uint32_t)scaled);
    r->span=a->hi-a->lo;
    r->mean_mv=mv;
    if(a->lo<=16 || a->hi>=4079)r->flags|=AC_RAIL;
    // Narrow residuals on a lightly loaded probe are ambiguous. A low
    // impedance source can suppress U entirely. Require larger J1 there.
    bool flat=r->u_rms<v+2;
    bool contact=!x->opening && r->i_rms>=8*v;
    if(!contact){s->valid=0;return;}
    r->flags|=AC_CONTACT;
    unsigned id=(x->fi<<3)|x->level|(x->shunt==10000?64u:0);
    uint32_t now=x->stamp;
    if(!s->valid || s->identity!=id || (uint32_t)(now-s->stamp)>1300u ||
       x->ref16>s->ref16+32 || s->ref16>x->ref16+32){
        *s=(AcState){.valid=1,.anchor=mv,.turn=now,.identity=id,.ref16=x->ref16};
    }
    s->stamp=now;
    // A weak source locking to our drive can have little residual in U/I.
    if(r->rms100>=(flat || x->shunt==10000 || r->i_rms<14*v ? 500u:300u))r->flags|=AC_SWING;
    if((r->rms100>=150 || mv>=100 || mv<=-100) &&
       r->u_error>=4+3*v && r->i_error>=4+4*v)r->flags|=AC_DISTORTION;
    // Two excursions in opposite directions, not necessarily through zero.
    if((uint32_t)(now-s->turn)>6000u){
        s->direction=0;s->anchor=mv;s->turn=now;
    }
    if((s->direction==1 && mv>s->anchor) || (s->direction==-1 && mv<s->anchor))
        s->anchor=mv;
    int change=mv-s->anchor;
    int step=flat ? 180 : 70;
    if(change>=step || change<=-step){
        int dir=change>0?1:-1;
        if(dir==-s->direction)r->flags|=AC_REVERSAL;
        s->direction=dir;s->anchor=mv;s->turn=now;
    }
    s->history=((s->history<<1)|!!(r->flags&(AC_SWING|AC_DISTORTION)))&7;
    // Only on a current hit. No held positive after the signal disappears.
    if((r->flags&AC_REVERSAL) || ((s->history&1) && (s->history&6)))
        r->flags|=AC_DETECTED;
}
