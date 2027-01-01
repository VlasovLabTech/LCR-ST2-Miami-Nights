/* Pulse-mode diode measurement. HOLD is owned by the caller. */
enum { D_WAIT=0,D_OL=1,D_SHORT=2,D_LIMIT=3,D_VF=4,D_WEAK=5,D_CLIP=6,D_AT800=7 };
enum { D_RANGE_A=8,D_RANGE_B=9 };
/* A narrow peak can be just one acquisition wide. */
static int current20(unsigned k){
    return I[50+k%200];
}
/* In reduced range the reverse J1 lobe is wide and is not clipped.
   Centre it by its half-height edges. Use the same inner 25 us of the
   62.5 us plateau on both sides. All currents here are estimates with
   respect to the nominal 2054 ADC zero. */
static unsigned reduced30(unsigned lo,unsigned hi,unsigned klo,unsigned khi,
                          unsigned low,unsigned high,unsigned span){
    int sign=d.v.side30?-1:1;
    unsigned k=sign>0?khi:klo;
    d.v.ir30=d.v.vr30=0;
    if(span<28 || (sign>0?low:high))return D_OL<<12;
    if(low || high)return (sign>0?D_RANGE_A:D_RANGE_B)<<12;
    int base=J20[50+(k+50)%200],height=sign*((int)J20[50+k]-base);
    if(height<35 || lo<=16 || hi>=4079)return D_LIMIT<<12;
    int a=1,b=1;
    while(a<22 && 2*sign*((int)J20[50+(k+200-a)%200]-base)>=height)++a;
    while(b<22 && 2*sign*((int)J20[50+(k+b)%200]-base)>=height)++b;
    if(a+b<12 || a+b>20)return D_LIMIT<<12;
    k=(k+200+(b-a)/2)%200;
    int i=0,v=0,ir=0,vr=0;
    int il=4096,ih=0,vl=4096,vh=0,fl=4096,fh=0;
    for(unsigned t=0;t<5;t++){
        unsigned r=(k+t+198)%200,f=(r+100)%200;
        int ic=current20(r),vc=J20[50+r],fc=J20[50+f];
        if(ic<il)il=ic;
        if(ic>ih)ih=ic;
        if(vc<vl)vl=vc;
        if(vc>vh)vh=vc;
        if(fc<fl)fl=fc;
        if(fc>fh)fh=fc;
        ir+=ic;vr+=vc;i+=current20(f);v+=fc;
    }
    ir=sign*(2054-(ir+2)/5);vr=sign*((vr+2)/5-2054);
    i=sign*((i+2)/5-2054);v=sign*(2054-(v+2)/5);
    if(ir>i || i< -14)return D_OL<<12; /* immediate reversed contact */
    if(i<14 || ir>i || vr<15)return D_LIMIT<<12;
    /* A complete forward plateau is needed for feedback, just like IR. */
    int net=0;
    for(unsigned t=0;t<5;t++){
        int err=sign*(current20(k+t+98)-2054)-i;
        net+=err<0?-err:err;
    }
    if(net>50+i/6)return D_LIMIT<<12;
    if(v<14 || v>620 || fh-fl>20)return D_LIMIT<<12;
    /* Decline a number on an edge, below the noise floor, or on a
       steep reverse plateau. Never treat a transient peak as IR. */
    if(ir>=15 && ih-il<=8+ir/10 && vh-vl<=10 && 2*ir<i){
        d.v.ir30=(ir*275+136)/273;
        d.v.vr30=(vr*10577+5000)/10000;
    }
    return ((unsigned)i<<16)|((i<48 || v<33?D_WEAK:D_VF)<<12)|
           ((sign<0)<<11)|(unsigned)v;
}
/* Early audio only, never a resistance measurement. At full drive there
   are two 200-sample periods in I. Require four alternating rail pulses,
   at least two matching samples per lobe, and exclude mux settling.
   The independent small probe and the transition to R stay unchanged. */
static bool repeated_short(void){
    /* A contact may close part-way through U. Use the complete last
       period, closest in time to I. Ignore the initial baseline step. */
    unsigned lo=4095,hi=0;
    for(unsigned k=200;k<400;k++){
        if(U[k]<lo)lo=U[k];
        if(U[k]>hi)hi=U[k];
    }
    if(lo<1536 || hi>2560 || hi-lo>=64)return false;
    unsigned hits=0;
    for(unsigned k=16;k<100;k++){
        if((I[k]<=16 && I[k+100]>=4079 && I[k+200]<=16 && I[k+300]>=4079) ||
           (I[k]>=4079 && I[k+100]<=16 && I[k+200]>=4079 && I[k+300]<=16)){
            if(++hits==2)return true;
        }
    }
    return false;
}
static unsigned estimate20(void){
    unsigned lo=4095,hi=0,klo=0,khi=0;
    unsigned clipped=0;
    unsigned clip_at=0;
    unsigned ilo=4095,ihi=0;
    unsigned low=0,umin=4095,umax=0;
    unsigned signs=0;
    for(unsigned k=0;k<200;k++){
        unsigned raw=I[k+50];
        clipped+=raw<=16 || raw>=4079;
        if(raw<=16 || raw>=4079)clip_at=k;
        if(raw<ilo)ilo=raw;
        if(raw>ihi)ihi=raw;
        low+=raw<=16;
        if(raw<1754)signs|=1;
        if(raw>2354)signs|=2;
        unsigned v=U[50+k];
        if(v<umin)umin=v;
        if(v>umax)umax=v;
        unsigned j=J20[k+50];
        if(j<lo){lo=j;klo=k;}
        if(j>hi){hi=j;khi=k;}
    }
    /* Short: collapsed differential U plus bilateral I saturation.
       A leaky Schottky can saturate only one I lobe with U still high. */
    unsigned high=clipped-low;
    /* A narrow, flat U and two repeated current periods can confirm
       the tone in this frame. Weaker candidates need the small probe. */
    if(signs==3 && (umax-umin<64 || (PROBE26 ?
       (umax-umin<170 && !!low==!!high) : (low && high && umax-umin<720)))){
        if(!RANGE30 && !PROBE26 &&
           low>=2 && high>=2 && low<=10 && high<=10 && repeated_short())
            d.tone=1;
        return D_SHORT<<12;
    }
    S31.fast=0;
    if(RANGE30==WIDE31)return reduced30(lo,hi,klo,khi,low,high,ihi-ilo);
    if(low && high)return D_OL<<12;
    if((low && !high) || (high && !low)){
        /* I is clipped at one end. Require a large opposite U lobe and
           independent agreement with J1. No DC leakage or Vf estimate. */
        int a=umax-2054,b=2054-umin;
        if(!PROBE26 && a>=30 && b>=30 &&
           (high ? (b>=900 && b>2*a && hi+lo>=4140) :
                   (a>=900 && a>2*b && hi+lo<=4076))){
            int base=(current20(clip_at+50)+current20(clip_at+150)+1)/2;
            for(unsigned t=95;t<=105;t++){
                int delta=base-current20(clip_at+t);
                if((low?-delta:delta)>=24)S31.fast=1;
            }
            return (high?D_RANGE_A:D_RANGE_B)<<12;
        }
        return D_CLIP<<12;
    }
    if(PROBE26)return D_OL<<12; /* immediately request normal drive */
    if(hi-lo<60)return D_LIMIT<<12;
    if(clipped)return D_LIMIT<<12; /* indication only, never touch drive */
    int asym=(int)(hi+lo)-4108;
    if(ihi-ilo<24)return D_OL<<12;
    if(lo>=2054 || hi<=2054)return D_LIMIT<<12;
    /* A weak high-Vf junction may leave J1 almost symmetric. Require
       actual directional conduction; symmetric R or C remains NO D. */
    if(asym>-32 && asym<32){
        int up=(int)ihi-2054,down=2054-(int)ilo;
        if(up<2*down+16 && down<2*up+16)return D_OL<<12;
        asym=up-down;
    }
    int sign=asym>0?1:-1;
    unsigned k=sign>0?klo:khi;
    /* I and J1 are sequential windows. Never assume identical phase. */
    int peak=-4096,reverse=-4096;
    for(int s=-2;s<=2;s++){
        int f=sign*(current20(k+200+s)-2054);
        int b=sign*(2054-current20(k+100+s));
        if(f>peak)peak=f;
        if(b>reverse)reverse=b;
    }
    if(peak<14 || 2*reverse>peak+6)return D_OL<<12;
    int ip=2054+sign*peak,drive=peak;
    int mv=(sign*(2054-J20[k+50])*10577+5000)/10000;
    enum { MAX_MV=1740, WEAK_MV=1580 };
    if(mv<15 || mv>MAX_MV || ip<=16 || ip>=4079 || hi-lo<900)return D_LIMIT<<12;
    unsigned state=(mv>WEAK_MV || drive<48 || mv<35)?D_WEAK:D_VF;
    /* Pass raw I codes and unsigned J excursion to the task. Recompute
       the legacy mV word there, without rounding interpolation inputs. */
    return ((unsigned)peak<<16)|(state<<12)|((sign<0)<<11)|(sign*(2054-J20[k+50]));
}
static unsigned ua27(unsigned code){return (code*275u+136u)/273u;}
/* 2*atanh(x) expansion. For high/low <= 2 the omitted x^5 term
   is small compared with quantisation. No libm on the target. */
static float ratio27(float hi,float lo){
    float x=(hi-lo)/(hi+lo);
    return x*(1.f+x*x*(1.f/3.f));
}
/* D31. One nominal current, two ways to obtain the point:
   1. a confirmed crossing on an unchanged train of full impulses
   2. closed-loop amplitude adjustment between complete U/I/J1 triples.
   The controller never uses the smoothed display voltage as feedback.
   A code of 993 is 1000.27 uA on the nominal x8 / 100-ohm range. */
enum { GOAL31=993, BAND31=19, WIDE_REQUEST=4096, LOWEST31=32,
       CROSS31=7, QUALIFY31=300 };
static int abs31(int x){return x<0?-x:x;}
/* D32 only. Measured values are never corrected in the feedback path.
   Track the descending 800 uA crossing only on the SAME full drive that
   produced the 1 mA bracket. Settle once per contact, including fallback. */
enum { PENDING800=1, USE800=2, USE1000=3, I800=795 };
static unsigned select32(unsigned i,unsigned j,int dv,unsigned now){
    unsigned v=d.point.locked, last=d.point.i;
    if(v<=620 || v>1250)S31.pick=USE1000;
    if(S31.pick==PENDING800){
        if(i>=I800 || i<320 || dv< -8 || dv>75)S31.pick=0;
        else S31.pick=USE800;
    }
    if(!S31.pick){
        if(last>=I800 && last<=1200 && i<I800 && i>=535 &&
           last<=2*i && dv>=-3 && dv<=62){
            float w=ratio27(800.f*273.f/275.f,i)/ratio27(last,i);
            unsigned alt=(u16)((j+dv*w)*1.0577f+.5f);
            if(alt<=v && v-alt<=64){
                S31.alt=alt;
                S31.hi8=last;
                S31.lo8=i;
                S31.pick=PENDING800;
            }
        }
        if(!S31.pick && (i<I800 || now-S31.lockAt>240))S31.pick=USE1000;
    }
    if(d.point.pending || S31.pick<USE800)return 0;
    return S31.pick==USE800 ? S31.alt : v;
}
/* Return the number of mV to subtract for a meter-comparison estimate.
   Keep the IMPLICIT scale at unity for short-pulse low drops, unbracketed
   crests and out-of-range / LED observations. Also expose raw mV via USB. */
static unsigned trim_1ma(unsigned mv){
    if(mv<=250 || mv>=1400)return 0;
    if(mv<500)return ((mv-250)*48+500)/1000;
    unsigned t=(mv*24+500)/1000;
    if(mv>620)t+=mv>=700?23:((mv-620)*23+40)/80;
    if(mv>1220)t=(t*(1400-mv)+90)/180;
    return t;
}
static unsigned trim32(unsigned q){
    unsigned mv=q&2047;
    if(q>>12==CROSS31){
        if(S31.pick==USE800){
            unsigned t=mv>620?(mv-620+2)/5:0;
            if(t>16)t=16;
            return t+(mv>820?(mv-820+20)/40:0);
        }
        return trim_1ma(mv);
    }
    if(RANGE30==WIDE31 && (q>>12==D_VF || q>>12==D_WEAK) &&
       d.point.i>=GOAL31-BAND31 && d.point.i<=GOAL31+BAND31){
        /* Taper through the weak/normal boundary down to the ADC floor. */
        if(mv<36)return mv>18?(mv-18+1)/3:0;
        if(mv<=72)return (mv+3)/6;
        if(mv<150)return ((150-mv)*12+39)/78;
    }
    return 0;
}
/* An initial one-sided current rail can be charge redistribution. A
   persistent weak wide plateau, or repeated unusable J1, gets one return
   to short drive. Keep the wide path inhibited until release. */
static void retry32(void){
    S31.retry=1;
    S31.bad=0;
    S31.request=FULL31;
}
/* Display-only bridge through a servo step. The ADC result, feedback,
   polarity check and the original tick for the last number are independent.
   The recent word stores a 16-bit tick and the range/side/Vf tuple. */
enum { KEEP33=200, GAP33=140, RECOVERED33=3 };
static unsigned held33(void){
    unsigned last=S31.recent;
    if((u16)(TICKS-(last>>16))>KEEP33 ||
       ((last>>12)&15)!=RANGE30)return 0;
    return last&4095;
}
static void remember33(unsigned now,unsigned q){
    if(!RANGE30 || ((q^S31.recent)&2048) ||
       (u16)(now-(S31.recent>>16))>KEEP33)S31.recent=0;
    if(RANGE30 && (d.diode_result&2047)){
        unsigned v=d.diode_result;
        S31.recent=(now<<16)|(RANGE30<<12)|((v&4095)-trim32(v));
    }
}
/* A single missing I window can occur between U and J1 samples.
   Report NO D immediately, never count the gap as a measurement.
   Keep the completed 800 uA bracket privately for a short return only.
   No pending bracket and no stale 1 mA capture can enter this path. */
static int gap33(unsigned now,unsigned prev){
    if(RANGE30 || S31.pick!=USE800 || !d.point.locked ||
       !d.npairs || d.point.pending || now-d.iv_time>GAP33)return 0;
    if(!S31.bad)S31.bad=1+((prev>>11)&1);
    d.diode_result=D_OL<<12;
    return 1;
}
/* Return true only if the previous operating point is still consistent.
   Use the last real current and J1, not the held reference voltage. */
static int resume33(unsigned now,unsigned q,unsigned i,int dv){
    return now-d.iv_time<=GAP33 && S31.bad==1u+((q>>11)&1) &&
        d.npairs && i<I800 && i>=100 && abs31(dv)<=24 &&
        5*abs31((int)i-d.point.i)<=d.point.i;
}
/* Fresh full-amplitude samples only. The interpolator is local in log I.
   Reject a solitary dropout or a crossing with a large J1 discontinuity.
   No per-voltage correction is applied. */
static void cross31(unsigned i,unsigned j,int dv){
    unsigned last=d.point.i;
    if(d.point.pending){
        if(i>=GOAL31 || i<320 || dv< -8 || dv>75)d.point.locked=0;
        --d.point.pending;
    }
    if(d.point.locked)return;
    if(i>=GOAL31){
        if(d.point.above<2)++d.point.above;
    }else{
        /* At contact the first admissible point can be the only one
           above target. Require two confirming points below in that
           case, and reject a lone upward spike later in a run. */
        if((d.point.above==2 || (d.npairs==1 && d.point.above && last<=1190)) &&
           last<=1490 && i>=660 && last<=2*i &&
           dv>=-3 && dv<=62){
            float w=ratio27(1000.f*273.f/275.f,i)/ratio27(last,i);
            d.point.locked=(u16)((j+dv*w)*1.0577f+.5f);
            d.point.high=last;
            d.point.low=i;
            d.point.pending=d.point.above==2?1:2;
        }
        d.point.above=0;
    }
}
/* No voltage or current model is assumed for the load. A measured
   bracket belongs to one waveform only. Drop a stale bound on drift. */
static void adjust31(int error){
    int a=AMP31,wide=RANGE30==WIDE31;
    if(error>0){
        S31.upper=a;
        if(S31.lower+1>=a)S31.lower=0;
    }else{
        S31.lower=a;
        if(S31.upper<=a+1)S31.upper=FULL31+1;
    }
    int step=wide?(abs31(error)+3)/6:(abs31(error)+1)/2;
    if(step> a/4)step=a/4;
    int next=a+(error>0?-step:step);
    if(next<=S31.lower || next>=S31.upper)
        next=(S31.lower+S31.upper)/2;
    if(next<LOWEST31)next=LOWEST31;
    if(next!=a)S31.request=next|(wide?WIDE_REQUEST:0);
}
__attribute__((noinline))
static void measure20(void){
    d.tone=0;
    unsigned sample=estimate20(),prev=d.start_ms;
    unsigned i=sample>>16,j=sample&2047,q=sample&0xffff;
    unsigned now=TICKS;
    int dv=(int)d.point.j-(int)j;
    if(q==(D_SHORT<<12) && prev==q)d.tone=1;
    d.start_ms=q;
    if(!i){
        vf_reset();
        S31.recent=0;
        if(q==(D_OL<<12) && gap33(now,prev))return;
        d.npairs=0;
        d.point.locked=0;
        S31.streak=0;
        S31.pick=S31.near=0;
        if(S31.retry)S31.fast=0; /* allow the new insertion transient to decay */
        if(q==(D_OL<<12) || q==(D_SHORT<<12))S31.retry=0;
        if(RANGE30==WIDE31 && q==(D_LIMIT<<12)){
            if(++S31.bad>=12){retry32();q=0;}
        }else S31.bad=0;
        if(!PROBE26){
            if(q!=prev || now-d.iv_time>100){S31.since=now;d.v.pad=S31.consecutive=0;}
            if(q>=(D_RANGE_A<<12)){
                if(d.v.pad<4)++d.v.pad;
                if(!S31.fast)S31.consecutive=0;
                else if(S31.consecutive<4)++S31.consecutive;
                if(d.v.pad==4 && (RANGE30 || S31.consecutive==4 || now-S31.since>=QUALIFY31)){
                    d.v.side30=q==(D_RANGE_B<<12);
                    if(RANGE30==WIDE31)adjust31(1800);
                    else if(S31.retry){
                        if(AMP31>40)S31.request=RANGE30?AMP31*7/8:1800;
                    }
                    else if(S31.consecutive==4 || (RANGE30 && AMP31<=1400)){
                        S31.lower=0;S31.upper=FULL31+1;
                        S31.request=WIDE_REQUEST|576;
                    }else S31.request=RANGE30?AMP31*7/8:1800;
                }
                q=S31.request || now-S31.since<500?0:D_LIMIT<<12;
            }else if(q==(D_CLIP<<12))q=D_LIMIT<<12;
            if(RANGE30 && q==(D_OL<<12))S31.request=FULL31;
        }
        d.iv_time=now;
        d.diode_result=q;
        return;
    }
    if(!RANGE30 && S31.bad){
        if(resume33(now,q,i,dv)){
            prev=q;
            d.iv_time=now;
            d.point.above=RECOVERED33;
        }else d.npairs=0;
        S31.bad=0;
    }
    if(((prev^q)&2048) || (d.npairs && abs31(dv)>95))S31.recent=0;
    if(!d.npairs || ((prev^q)&2048) || now-d.iv_time>100 || abs31(dv)>95){
        vf_reset();
        S31.pick=S31.near=0;
        d.npairs=d.point.above=d.point.pending=0;
        d.point.locked=0;
        S31.streak=0;
        S31.since=now;
    }
    d.v.pad=0;
    d.iv_time=now;
    if(RANGE30==WIDE31 && i<500 && j>=115){
        if(++S31.bad>=6){
            retry32();
            d.diode_result=0;
            return;
        }
    }else S31.bad=0;
    unsigned chosen=0;
    if(!RANGE30){
        if(!d.point.locked){S31.pick=0;S31.lockAt=now;}
        cross31(i,j,dv);
        if(d.point.locked)chosen=select32(i,j,dv,now);
    }
    if(!RANGE30 && !d.point.locked && i<GOAL31-BAND31 && q>>12==D_VF){
        if(d.npairs && i>d.point.i+35u)vf_reset();
        vf_append(i,j);
    }else vf_reset();
    d.point.i=i;d.point.j=j;
    if(d.npairs<6)++d.npairs;
    if(d.point.locked){
        d.diode_result=chosen?(CROSS31<<12)|(q&2048)|chosen:0;
        return;
    }
    int error=(int)i-GOAL31;
    /* Keep a confirmed narrow point visible through brief excursions.
       A persistent offset must eventually retune even inside 3.8%. */
    int tracked=S31.near && abs31(error)<=38;
    if(RANGE30==NARROW31){
        if(abs31(error)>38)S31.near=0;
        else if(abs31(error)>BAND31 && S31.near){
            --S31.near;
            error=0;
        }
    }
    /* Check change over a whole block, not just adjacent samples.
       Wait out the insertion transient even without a clipped sample. */
    if(!S31.streak ||
       (!tracked && abs31((int)i-S31.anchorI)>25) ||
       abs31((int)j-S31.anchorV)>5){
        S31.streak=1;S31.anchorI=i;S31.anchorV=j;
    }else if(S31.streak<8)++S31.streak;
    if(S31.streak==8 && (RANGE30 || now-S31.since>=QUALIFY31) &&
       (error>BAND31 || (RANGE30 && error< -BAND31))){
        d.v.side30=(q>>11)&1;
        adjust31(error);
    }
    if(RANGE30==NARROW31 && S31.streak>=6 && abs31((int)i-GOAL31)<=BAND31)S31.near=8;
    int mv=(j*10577u+5000u)/10000u;
    if(S31.streak==1)d.iv_mean=mv;
    else d.iv_mean+=.08f*(mv-d.iv_mean);
    /* Do not show passing values while the baseline is sliding.
       One 6-frame wait on each new nearly stationary point. */
    if(S31.request || (S31.streak<8 && (error>BAND31 || (RANGE30 && error< -BAND31)) && now-S31.since<=550) ||
       (error>BAND31 && !RANGE30 && now-S31.since<QUALIFY31))d.diode_result=0;
    else if(S31.streak<6)d.diode_result=now-S31.since>550?D_LIMIT<<12:0;
    else d.diode_result=(q&0xf800u)|(unsigned)(d.iv_mean+.5f);
    remember33(now,q);
}
