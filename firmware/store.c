#include "app.h"
#include <string.h>
#include <math.h>

Preferences cfg;
const IdleInterval sleep_times[TIMER_CHOICES]={
    {0,"OFF"}, {1,"1 MIN"}, {2,"2 MIN"}, {3,"3 MIN"}, {5,"5 MIN"}
};
const IdleInterval power_times[TIMER_CHOICES]={
    {0,"OFF"}, {5,"5 MIN"}, {10,"10 MIN"}, {15,"15 MIN"}, {30,"30 MIN"}
};
const uint8_t options[SETTINGS_COUNT] = {
    [SPEED]=3,[START]=5,[GRIP]=3,[LIGHT]=10,[SLEEP]=TIMER_CHOICES,[POWER]=TIMER_CHOICES,
    [METHOD]=2,[SOUND]=11,[INTRO]=2,[USB]=2,[BATTERY]=3,[PROFILE]=4,[MENU_FX]=2,[DC_GUARD]=2
};
// Wheel order only. Keep the IDs and stored preferences in their original slots.
const uint8_t settings_order[SETTINGS_COUNT]={
    SPEED,METHOD,
    START,GRIP,LIGHT,INTRO,
    SOUND,PROFILE,MENU_FX,
    SLEEP,POWER,BATTERY,
    USB,DC_GUARD,CAL,ABOUT,RESET,RESTART
};
unsigned setting_index(unsigned id){
    for(unsigned i=0;i<SETTINGS_COUNT;i++)if(settings_order[i]==id)return i;
    return 0;
}
static const Preferences initial = {
    .opt={[SPEED]=M_ADAPTIVE,[LIGHT]=6,[SOUND]=4,[INTRO]=1,[USB]=1,[BATTERY]=1,
          [SLEEP]=2,[POWER]=2,[METHOD]=M_VLASOV},
    .profile=AUDIO_A,.menu_fx=1,.dc_guard=1,.dc_tag=DC_GUARD_TAG,
    .tune={{4,1,0,0},{2,1,0,0},{2,1,0,0},{4,1,0,0}},
    .sweep=M_C,.sort=M_R,.tolerance=1,
    .mantissa={470,470,100},.exponent={-1,-8,-7},
    .tools={.low=300,.high=360,.hyst=5,.start=50,.stop=320,.limit=10},
    .trend={.low=0,.high=500,.span=2}
};
static const float decade[]={1e-14f,1e-13f,1e-12f,1e-11f,1e-10f,1e-9f,1e-8f,1e-7f,
    1e-6f,1e-5f,1e-4f,1e-3f,.01f,.1f,1.f,10.f,100.f,1e3f,1e4f,1e5f};
float stored_nominal(unsigned i) {
    return cfg.mantissa[i]*decade[cfg.exponent[i]+14];
}
float nominal(unsigned i) {
    return a.dialog==NOMINAL ? a.nom*decade[a.exp+14] : stored_nominal(i);
}
float tolerance(void) {
    static const float percent[]={.5f,1,2,5,10};
    return percent[cfg.tolerance];
}
static bool sane(const Preferences *p) {
    for(unsigned i=0;i<PROFILE;i++) if(options[i] && p->opt[i]>=options[i])return false;
    for(unsigned i=0;i<4;i++){
        const Tune *t=&p->tune[i];
        if(t->fi>4 || t->level>3 || t->left>3 || t->right>3)return false;
    }
    for(unsigned i=0;i<3;i++)
        if(p->exponent[i]<-14 || p->exponent[i]>5 ||
           p->mantissa[i]<100 || p->mantissa[i]>999)return false;
    return p->sweep>=1 && p->sweep<=3 && p->level<=3 && p->sort>=1 && p->sort<=3 &&
           p->tolerance<5 && p->user_cal<=2;
}
void choose_cal(void) {
    if(cfg.user_cal==1 && meter_calibration(&cfg.table)==3){ a.source=3; return; }
    if(cfg.user_cal==2 && meter_calibration((void *)0x08005800)==3){ a.source=2; return; }
    cfg.user_cal=0;
    a.source=meter_calibration(NULL);
}
void defaults(void) { cfg=initial; choose_cal(); }

/* Older complete page remains readable until the final commit word and
 * the CRC of the new record are both verified. No writes in the IAP prefix. */
typedef struct {
    uint32_t magic,seq;
    Preferences payload;
    uint32_t crc,commit;
} Record;
_Static_assert(sizeof(Record)==1064 && sizeof(Preferences)==1048 && sizeof(MeterCal)==968,
               "schema 5 record layout");
_Static_assert(offsetof(Preferences,profile)==46 && offsetof(Preferences,table)==48,
               "profile and menu_fx replace two padding bytes before calibration");
_Static_assert(offsetof(Preferences,dc_guard)==1046,"use only trailing padding");
_Static_assert(offsetof(Preferences,v_pref)==35 && offsetof(Preferences,mantissa)==36,"voltage slot");
_Static_assert(offsetof(Preferences,tools.contact_slow)==1033 &&
               offsetof(Preferences,tools.contact_options)==1035 &&
               offsetof(Preferences,trend)==1036,"CONTACT uses only schema 5 padding");
enum { CONTACT_C1=0xb6, CONTACT_C2=0xd8 };
// Reuse old padding. On flash a short trend is always encoded as a valid
// 10 s window for older firmware. The original pages and their CRC stay valid.
#define VOLT_TAG 0xa0u
// T8 uses only the last byte of the original TrendConfig padding. Keep
// both the schema and the existing Voltage and 2 s encodings intact.
_Static_assert(offsetof(Preferences,trend)+offsetof(TrendConfig,lpf)==1045,"Trend LPF slot");
#define TREND_TAG 0xc0u
// Persist LIVE in the spare tag bits so pre-T8 readers see a valid MIN/MAX
// record. The original trace byte must remain either zero or one on flash.
#define LIVE_TAG 0xc4u
#define MAGIC_V1 0x01424c56u
#define MAGIC_V2 0x02424c56u
#define MAGIC_V3 0x03424c56u
#define MAGIC_V4 0x04424c56u
#define MAGIC 0x05424c56u
#define COMMITTED 0x53415645u
static const Record *const slots[2]={(void *)0x0803f000,(void *)0x0803f800};
/* Schema 1 ended immediately after the user calibration table. Keep that
 * prefix byte-for-byte and migrate only in RAM until the next normal save. */
enum { OLD_CRC=offsetof(Record,payload.tools), V2_CRC=offsetof(Record,payload.trend) };
_Static_assert(OLD_CRC==1024,"schema 1 calibration offset");
_Static_assert(V2_CRC==1044,"schema 2 tool offset");
static bool valid(const Record *p) {
    if(p->magic!=MAGIC && p->payload.opt[POWER]>3)return false;
    if(p->magic==MAGIC_V1 || p->magic==MAGIC_V2){
        unsigned end=p->magic==MAGIC_V1?OLD_CRC:V2_CRC;
        uint32_t tail[2];
        memcpy(tail,(const uint8_t *)p+end,sizeof tail);
        return tail[1]==COMMITTED && tail[0]==crc32(p,end) && sane(&p->payload) &&
            (p->magic==MAGIC_V1 || tool_sane(&p->payload.tools));
    }
    if(p->magic!=MAGIC_V3){
        if(p->magic!=MAGIC_V4 && p->magic!=MAGIC)return false;
        if(p->payload.profile>AUDIO_B || p->payload.menu_fx>1)return false;
    }
    TrendConfig stored=p->payload.trend;
    stored.lpf=0; // arbitrary padding in legacy records, checked on decode
    return p->commit==COMMITTED &&
        p->crc==crc32(p,offsetof(Record,crc)) && sane(&p->payload) && tool_sane(&p->payload.tools) &&
        stored.trace<=TRACE_AVG && trend_sane(&stored);
}
static const Record *latest(void) {
    bool first=valid(slots[0]),second=valid(slots[1]);
    if(first && (!second || (int32_t)(slots[0]->seq-slots[1]->seq)>0))return slots[0];
    return second?slots[1]:NULL;
}
// Decode both for boot and comparison. A blank chip already represents
// defaults. A schema upgrade alone must not trigger an erase, either.
static void saved_preferences(Preferences *out,const Record *p) {
    if(p && p->magic==MAGIC){
        *out=p->payload;
        // Old padding is unspecified. A 2 ms selection is stored as the
        // existing 5 ms index plus a tag, so rollback can still read the page.
        ToolConfig *t=&out->tools;
        unsigned tag=t->contact_options;
        if(t->contact_slow>1 || t->contact_short>1 || (tag!=CONTACT_C1 && (tag&0xfc)!=CONTACT_C2)){
            t->contact_slow=t->contact_short=0;
            tag=0;
        }
        if(t->break_delay!=1)t->contact_short=0;
        t->contact_options=(tag&0xfc)==CONTACT_C2 ? tag&3 : 0;
        unsigned code=out->trend.lpf;
        if(code>=LIVE_TAG && code<=LIVE_TAG+2){
            out->trend.trace=TRACE_LIVE;
            out->trend.lpf=code-LIVE_TAG;
        }else out->trend.lpf=(code==TREND_TAG+1 || code==TREND_TAG+2)?code-TREND_TAG:0;
        unsigned v=out->v_pref;
        out->v_pref=0;
        if((v&0xf0)==VOLT_TAG){
            out->v_pref=v&7;
            if(v&8)out->trend.window=3;
        }
        // In 1.5.b, OFF and unassigned tail padding had identical bytes.
        // Explicit OFF in this release has the same tag as all other choices.
        if(out->dc_guard>=4 || out->dc_tag!=DC_GUARD_TAG){
            out->dc_guard=initial.dc_guard;
            out->dc_tag=initial.dc_tag;
        }else out->dc_guard=!!out->dc_guard; // all tagged thresholds map to ON
        return;
    }
    *out=initial;
    if(!p)return;
    size_t bytes=p->magic==MAGIC_V1?offsetof(Preferences,tools):
        p->magic==MAGIC_V2?offsetof(Preferences,trend):sizeof *out;
    memcpy(out,&p->payload,bytes);
    out->tools.contact_slow=out->tools.contact_short=out->tools.contact_options=0;
    out->trend.lpf=0;
    out->v_pref=0;
    out->dc_guard=initial.dc_guard;
    out->dc_tag=initial.dc_tag;
    if(p->magic!=MAGIC_V4){
        out->profile=initial.profile;
        out->menu_fx=initial.menu_fx;
    }
    // Keep saved OFF and exact minute settings. Round retired 10/30 s up.
    static const uint8_t old_sleep[]={0,1,1,1,2};
    static const uint8_t old_power[]={0,1,3,4};
    out->opt[SLEEP]=p->magic==MAGIC_V1 ? 0 : old_sleep[out->opt[SLEEP]];
    out->opt[POWER]=old_power[out->opt[POWER]];
}
void load_config(void) {
    saved_preferences(&cfg,latest());
    choose_cal();
    a.dirty=0;
}
static bool persist(bool calibration_only) {
    const Record *prev=latest();
    Record r;
    Preferences *p=&r.payload;
    saved_preferences(p,prev);
    if(calibration_only){
        // Keep the last saved settings even if the running session has edits.
        if(p->user_cal==cfg.user_cal && !memcmp(&p->table,&cfg.table,sizeof cfg.table))return true;
        p->table=cfg.table;
        p->user_cal=cfg.user_cal;
    }else{
        if(!memcmp(p,&cfg,sizeof cfg))return true;
        *p=cfg;
    }
    if(!supply_ready() || !sane(p) ||
       !tool_sane(&p->tools) || !trend_sane(&p->trend))return false;
    const Record *to=slots[prev==slots[0]];
    // Retain the 500 mV encoding for rollback to the four-choice firmware.
    if(p->tools.contact_options)p->tools.contact_options|=CONTACT_C2;
    else if(p->tools.contact_slow || p->tools.contact_short)p->tools.contact_options=CONTACT_C1;
    if(p->dc_guard)p->dc_guard=3;
    if(p->v_pref || p->trend.window==3)p->v_pref=VOLT_TAG|(p->v_pref&7)|(p->trend.window==3?8:0);
    if(p->trend.window==3)p->trend.window=0;
    if(p->trend.trace==TRACE_LIVE){
        p->trend.trace=TRACE_MINMAX;
        p->trend.lpf|=LIVE_TAG;
    }else if(p->trend.lpf)p->trend.lpf|=TREND_TAG;
    r.magic=MAGIC;
    r.seq=prev?prev->seq+1:1;
    r.commit=COMMITTED;
    r.crc=crc32(&r,offsetof(Record,crc));
    const unsigned len=offsetof(Record,commit);
    const uint32_t addr=(uintptr_t)to;
    bool written=hal_flash_erase(addr) && hal_flash_write(addr,&r,len) &&
        !memcmp(to,&r,len) && hal_flash_write(addr+len,&r.commit,4) && valid(to);
    if(calibration_only && written)sound_play(FX_SAVE);
    return written;
}
bool save_config(void) {return persist(false);}

const char *const cal_names[CAL_ITEMS]={
    "SHORT","1 Ω","10 Ω","100 Ω","1 kΩ","10 kΩ","100 kΩ","1 MΩ","10 MΩ",
    "OPEN","10 V DC","USE WORKING","USE FACTORY","CAL TX"
};
static MeterCal draft;
void cal_begin(uint32_t now){
    draft=*meter_table();
    a.cal_rows=0;
    a.dialog=CAL_RUN;
    measure_start(now);
}
void cal_finish(bool success){
    hal_stop();
    if(success){
        draft.mask|=1u<<a.point;
        if(meter_calibration(&draft)!=3)success=false;
        else {
            cfg.table=draft;
            cfg.user_cal=1;
        }
    }
    choose_cal();
    a.dialog=success?CAL_OK:CAL_FAIL;
    if(success){
        a.mv=hal_battery_mv();
        if(!persist(true)){
            // Keep the valid result in RAM and retry at the next sleep or off.
            a.dirty=1;
            a.dialog=SAVE_FAIL;
        }
    }
    a.refresh=1;
}
void cal_feed(const MeterResult *v,uint32_t now){
    unsigned k=a.point, row=a.cal_rows;
    float z=fabsf(v->uncal);
    if(elapsed(now,a.acquisition.operation_at,CAL_TIMEOUT_MS)){
        cal_finish(false);
        return;
    }
    if(!elapsed(now,a.acquisition.capture_at,350) || !isfinite(z))return;
    if(v->status!=M_OK && !((k==CAL_OPEN || k==8) && v->status==M_OPEN))return;
    float extra=0;
    if(k==CAL_DC){
        if(z<9 || z>11)return;
    }else if(k==CAL_OPEN){
        extra=v->open_c*1e6f;
        if(z<1e5f || !(extra>0 && extra<.1f))return;
    }else if(!k){
        extra=v->short_l*1000.f;
        if(z>.5f || !isfinite(extra) || fabsf(extra)>.2f)return;
    }else if(k>=7){
        float ref=draft.z[row][k];
        if(z<ref*.70f || z>ref*1.30f)return;
    }else{
        float ref=decade[13+k];
        if(!cal_reference_ok(z,ref))return;
    }
    if(a.cal_n && fabsf(z-a.sum/a.cal_n)>.02f+.04f*z){
        a.cal_n=0;a.sum=0;a.sum_aux=0;
    }
    a.sum+=z; a.sum_aux+=extra;
    if(++a.cal_n<10)return;
    z=a.sum*.1f;
    if(k==CAL_DC){
        draft.dc=10.f/z;
        cal_finish(true);
        return;
    }
    draft.z[row][k]=z;
    if(!k)draft.l_mH[row]=a.sum_aux*.1f;
    if(k==CAL_OPEN)draft.c_uF[row]=a.sum_aux*.1f;
    if(++a.cal_rows==20)cal_finish(true);
    else measure_start(now);
}
