/* One frozen acquisition in spare EP1 slots. SCP02 can adjust the
 * passive Scope page only. No excitation or writes to storage. */
#include "app.h"
#include "scope.h"
#include <string.h>

// At 10 kHz: 2 blocks * 3 ADC inputs * 400 words + 200 DAC words.
enum { CHUNK=48, DC_COUNT=32, MAX_WORDS=2600 };
typedef struct {
    uint32_t seq,ms,ref_sum,hz,adc_step,dac_step;
    uint16_t samples,points,blocks;
    MeterPlan plan;
    uint8_t mode,channels,reserved[6];
} Header;
_Static_assert(sizeof(Header)==CHUNK && offsetof(Header,plan)==30,"SCP1 header");
static struct {
    Header header;
    uint16_t data[((MAX_WORDS+23)/24)*24];
} frame;
static uint32_t ticket,requested;
static unsigned part,total,dc_count;
static bool extended;
static uint32_t ac_windows,ac_hits;

void scope_cancel(void){
    ticket=part=total=dc_count=0;
}

bool scope_request(const uint32_t words[12],uint32_t now){
    // Feature 0 OUT: "ST2SCP01", nonzero client ticket, 36 zero bytes.
    if(words[0]!=0x53325453u || !words[2])return false;
    if(words[1]==0x31305043u || words[1]==0x33305043u){
        for(unsigned i=3;i<12;i++)if(words[i])return false;
    }else if(words[1]==0x32305043u){
        // ST2SCP02. Validate the entire 48-byte message before touching state.
        for(unsigned i=6;i<11;i++)if(words[i])return false;
        if(a.dialog!=NORMAL || words[11]!=crc32(words,44) || !wave_set(words[3],words[4],words[5],now))return false;
    }else return false;
    scope_cancel();
    extended=words[1]==0x33305043u;
    ticket=words[2];
    requested=now;
    if(a.page==UI_SCOPE && a.held)wave_reply();
    return true;
}

static void seal(unsigned count){
    unsigned bytes=count*2u;
    unsigned chunks=(bytes+CHUNK-1)/CHUNK;
    memset((uint8_t *)frame.data+bytes,0,chunks*CHUNK-bytes);
    total=1+chunks;
}

void scope_wave(const WaveInfo *w,const uint16_t *samples){
    if(!ticket || total)return;
    frame.header=(Header){
        .seq=w->seq,.ms=w->ms,.ref_sum=w->ref16,.hz=HAL_HZ,.adc_step=w->step,.samples=WAVE_N,
        .plan={0,0,w->gain,1,5,4,10000,w->cal_q15},.mode=M_V,.channels=1,
        .reserved={'S',1,w->base,w->edge,w->flags,(w->flags&WAVE_SYNC)?WAVE_TRIGGER:255}
    };
    memcpy(frame.data,samples,WAVE_N*sizeof(uint16_t));
    seal(WAVE_N);
}

void scope_ac(const MeterPlan *p,const HalSample *s,const uint16_t *dac,
              unsigned points,unsigned adc_step,unsigned dac_step,unsigned blocks,
              const LcrFrame *frame_data,uint32_t guard_info){
    // Called even without a USB request. Count actual foreground evaluations
    // separately from the ISR's 1X counter. No extrapolation across dropped data.
    bool tagged=frame_data && (guard_info>>24)==0x55;
    if(tagged && frame_data->capture){
        ac_windows++;
        if(frame_data->capture->result.flags&AC_DETECTED)ac_hits++;
    }
    if(!ticket || total)return;
    const unsigned channels=(s->j1 || frame_data) ? 3 : 2;
    frame.header=(Header){s->seq,ticks,guard_info,HAL_HZ,adc_step,dac_step,
        400,points,blocks,*p,app_mode(),channels,{0}};
    if(frame_data){
        // Wire order stays U,I[,J1]. B physically runs J1 -> U -> I.
        // For multi-block dwells append the exact estimator blocks after DAC.
        uint8_t *tag=frame.header.reserved;
        tag[0]='J'; tag[1]=SCOPE_J1_LAYOUT; tag[2]=frame_data->interval;
        tag[3]=1; // CH0 gain
        tag[4]=blocks>1 ? 2 : 1;
        tag[5]=1; // layout version
        memcpy(frame.data,blocks>1?frame_data->edge:frame_data->data,channels*800);
    }else{
        memcpy(frame.data,s->u,800);
        memcpy(frame.data+400,s->i,800);
        if(s->j1)memcpy(frame.data+800,s->j1,800);
    }
    memcpy(frame.data+400*channels,dac,points*2);
    unsigned size=400*channels+points;
    if(frame_data && blocks>1){
        memcpy(frame.data+size,frame_data->data,channels*800);
        size+=400*channels;
    }
    // Optional SCP03 keeps the original arrays and the full marker intact.
    // The high-rate frames already contain all quiet samples.
    unsigned n=(tagged && extended && p->fi<3 && frame_data->capture) ? 400u:0u;
    unsigned words=size+(n ? 8+16+n : 0);
    seal(words);
    if(tagged && total*CHUNK>=CHUNK+2*size+16){
        uint8_t *extra=(uint8_t *)(frame.data+size);
        memcpy(extra,"T11!",4);
        memcpy(extra+4,&frame_data->guard,sizeof frame_data->guard);
        if(n){
            const AcCapture *a=frame_data->capture;
            memcpy(extra+16,"AC11",4);
            uint16_t fields[]={p->fi==2?60:75,n,a->burst.n,a->burst.lo,a->burst.hi,a->result.rms100,
                a->result.u_rms,a->result.i_rms,a->result.u_error,a->result.i_error};
            memcpy(extra+20,fields,sizeof fields);
            memcpy(extra+40,&a->result.mean_mv,4);
            memcpy(extra+44,&a->result.flags,4);
            memcpy(extra+48,a->fast,n*2);
        }
        // 8 bytes of padding remain even in the full 100 kHz frame.
        if(extended && frame_data->capture && (n || p->fi>=3)){
            uint8_t *counts=extra+(n ? 48+2*n : 16);
            memcpy(counts,&ac_windows,4);
            memcpy(counts+4,&ac_hits,4);
        }
    }
}

void scope_restart(void){
    dc_count=0; // never splice across plan changes or a battery poll
}

void scope_dc(uint16_t code,uint32_t ref_sum,uint32_t seq,const MeterPlan *p){
    if(!ticket || total)return;
    uint32_t now=ticks;
    if(!dc_count)frame.header=(Header){seq,now,ref_sum,1000,0,0,
        DC_COUNT,0,0,*p,M_V,1,{0}};
    frame.data[dc_count]=code;
    frame.data[DC_COUNT+dc_count]=now-frame.header.ms;
    if(++dc_count==DC_COUNT)seal(DC_COUNT*2);
}

bool scope_packet(uint32_t words[16],uint32_t now){
    if(!ticket)return false;
    if(now-requested>3500){scope_cancel();return false;}
    if(!total)return false;
    words[0]=0x31504353u; // SCP1
    words[1]=ticket;
    words[2]=part|(total<<16);
    memcpy(words+3,(const uint8_t *)&frame+part*CHUNK,CHUNK);
    words[15]=crc32(words,60);
    if(++part==total)scope_cancel();
    return true;
}
