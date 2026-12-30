/* One temporary LCR configuration owned by a live, local USB session.
 * The link pump and application are both foreground code. No ISR mutates a.
 * No general key injection and no access to the settings or CAL pages. */
#include "app.h"
#include "scope.h"
#include <string.h>

enum { SET=1, RELEASE=2, KEEP=3, RING=4, TIMEOUT_MS=3000 };
enum { APPLIED, BAD_PLAN, BUSY, OWNER_LOST, NO_CAL };
static uint32_t reply[16];
static bool pending;

void remote_flush(void){
    pending=false;
    if(a.remote.token)remote_release(ticks);
}

bool remote_reply(uint32_t out[16]){
    if(!pending)return false;
    memcpy(out,reply,sizeof reply);
    pending=false;
    return true;
}

void remote_release(uint32_t now){
    if(!a.remote.token)return;
    uint8_t mode=a.remote.saved_mode;
    a.remote=(Remote){0};
    a.mode=mode;
    scope_cancel();
    remote_restart(now);
}

void remote_tick(uint32_t now){
    if(a.remote.token && (!a.external || !link_host() || a.sleeping || a.off ||
       a.low>=3 || elapsed(now,a.remote.last,TIMEOUT_MS)))remote_release(now);
}

static bool gain_ok(unsigned g,unsigned fi){
    return g && !(g&(g-1)) && g<=(fi>=3 ? 32u : 128u);
}

static unsigned apply(const uint32_t w[12],uint32_t now){
    const uint8_t *p=(const uint8_t*)&w[4];
    unsigned op=p[0],mode=p[1],fi=p[2],level=p[3],kind=p[4];
    unsigned gu=p[5],gi=p[6],speed=p[7];
    if(w[3]!=a.remote.token)return OWNER_LOST;
    if(op==RELEASE || op==KEEP){
        if(!a.remote.token)return OWNER_LOST;
        if(w[4]!=op || w[5])return BAD_PLAN;
        if(op==RELEASE)remote_release(now);
        else a.remote.last=now;
        return APPLIED;
    }
    if((op!=SET && op!=RING) || (op==RING && kind<REMOTE_IQ) ||
       mode>M_L || fi>4 || level>3 || kind>REMOTE_HYB ||
       speed>M_PRECISION || (mode!=M_L && kind!=REMOTE_FN))return BAD_PLAN;
    if(kind==REMOTE_VL && !vl_supported(fi,level))return BAD_PLAN;
    if(kind>=REMOTE_IQ){
        if(fi<2 || !gain_ok(gu,fi) || !gain_ok(gi,fi))return BAD_PLAN;
        if(kind==REMOTE_HYB && (fi!=VL_FI || level!=VL_LEVEL ||
            gu!=VL_U || gi!=VL_I))return BAD_PLAN;
    }else if(gu || gi)return BAD_PLAN;
    if(hal_guard_status() || a.page!=UI_LCR || a.mode>M_L || a.dialog!=NORMAL || a.focus ||
       a.held || a.zero || a.off || a.low || a.sleeping || a.notice ||
       a.save_warning || !a.external || !cfg.opt[USB] || !link_recording())return BUSY;
    if(kind!=REMOTE_FN && !meter_table())return NO_CAL;

    uint8_t original=a.remote.token ? a.remote.saved_mode : a.mode;
    scope_cancel();
    app_motion(now);
    a.remote=(Remote){w[2],now,original,fi,level,kind,gu,gi,speed,
                      op==RING,op==RING && a.remote.contact};
    a.mode=mode;
    remote_restart(now);
    return APPLIED;
}

/* 48-byte HID feature payload. A fresh request ID is also the new lease
 * token for SET. KEEP/RELEASE and later SETs must cite the current token.
 * The next ordinary ST2B report and a fresh scope frame verify the result. */
bool remote_request(const uint32_t w[12],uint32_t now){
    if(pending || memcmp(w,"ST2CTL01",8) || !w[2] || w[2]==w[3] ||
       w[6] || w[7] || w[8] || w[9] || w[10] || crc32(w,44)!=w[11])return false;
    remote_tick(now);
    unsigned status=apply(w,now);
    const MeterPlan *m=meter_plan();
    memset(reply,0,sizeof reply);
    memcpy(reply,"ACK1",4);
    reply[1]=w[2];
    reply[2]=status;
    reply[3]=a.remote.token;
    reply[4]=now;
    reply[5]=a.seq;
    if(a.remote.token){
        reply[6]=meter_hz[m->fi];
        reply[7]=m->level;
        reply[8]=m->gu;
        reply[9]=m->gi;
        reply[10]=m->ref;
        reply[11]=a.remote.kind;
        reply[12]=a.mode;
        reply[13]=active_speed();
    }
    reply[15]=crc32(reply,60);
    pending=true;
    return true;
}
