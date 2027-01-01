#include "app.h"
#include "mn_sounds.h"

/* Refer only to the selected scores. Never convert a divider to rounded Hz. */
typedef struct { const MnTone *notes; uint8_t count; } Score;
#define SCORE(x) { (x), sizeof(x)/sizeof(MnTone) }
#define PAIR(id,key) [FX_##id]={SCORE(mn_a_##key),SCORE(mn_b_##key)}
static const Score effects[][2]={
    PAIR(TICK,tick), PAIR(MODE,mode), PAIR(SELECT,select), PAIR(BACK,back),
    PAIR(UP,up), PAIR(DOWN,down), PAIR(ENABLE,enable), PAIR(DISABLE,disable),
    PAIR(LIMIT,limit), PAIR(HOLD,hold), PAIR(RESUME,resume),
    PAIR(SLEEP,sleep), PAIR(WAKE,wake), PAIR(SAVE,save),
    PAIR(BREAK,break), PAIR(PASS,pass), PAIR(FAIL,fail),
    PAIR(WATCH,watch), PAIR(TIMER,timer)
};
static const Score music[]={SCORE(mn_on3),SCORE(mn_off2)};
enum { QUIET, DECORATION, RESULT, ALARM, CARRIER };
enum { CONT_MIN_MS=36, CONT_TIMEOUT_MS=90 };
static volatile struct {
    const MnTone *next;
    uint16_t remaining_ms;
    uint8_t count, priority, event, min_tone_ms;
} player;

/* The foreground replaces one monophonic voice. SysTick advances it even
   during LCD transfers and WFI. No queue, no access to app state in IRQ. */
static inline unsigned lock(void){
    unsigned mask;
    __asm volatile("mrs %0, primask\n cpsid i":"=r"(mask)::"memory");
    return mask;
}
static inline void unlock(unsigned mask){
    __asm volatile("msr primask,%0"::"r"(mask):"memory");
}
static void silence(void){
    player.min_tone_ms=0;
    player.remaining_ms=player.count=player.priority=0;
    hal_pitch(0);
}
static void next_note(void){
    if(!player.count){silence();return;}
    const MnTone *n=player.next;
    player.next=n+1;
    --player.count;
    player.remaining_ms=n->ticks*5u;
    hal_pitch(n->divider);
}
void sound_tick(void){
    if(player.min_tone_ms)--player.min_tone_ms;
    if(player.remaining_ms && !--player.remaining_ms)next_note();
}
void sound_stop(void){
    unsigned mask=lock();
    silence();
    unlock(mask);
}
/* First four pitches of Coast Home, 335 ms including rests. The counter
 * runs in SysTick, so there is no extra wait before releasing PA9. */
static const MnTone coast_short[]={
    {2184,12},{0,3},{2598,12},{0,3},{2916,12},{0,3},{3273,22}
};
static const Score off_notice=SCORE(coast_short);
// Repeat the selected menu tick with the original 120 ms gap. Keep both
// scores in flash so the audio interrupt can read them without a buffer.
#define TICK_GAP {0,24}
static const MnTone arcade_pair[]={mn_a_tick[0],mn_a_tick[1],TICK_GAP,mn_a_tick[0],mn_a_tick[1]};
static const MnTone soft_pair[]={mn_b_tick[0],TICK_GAP,mn_b_tick[0]};
#undef TICK_GAP
static const Score sleep_notice[]={SCORE(arcade_pair),SCORE(soft_pair)};
static void play_score(Sound event,const Score *s,unsigned priority);
void sound_warning(SoundWarning cue){
    if(!cfg.opt[SOUND] || cfg.profile<AUDIO_A || a.low || a.off)return;
    unsigned soft=cfg.profile==AUDIO_B;
    const Score *s=cue==WARN_OFF ? &off_notice :
        cue==WARN_SLEEP ? &sleep_notice[soft] : &effects[FX_TICK][soft];
    // One cancellation tag for all countdowns. Do not cancel alarms.
    play_score(FX_SLEEP,s,DECORATION);
}
void sound_cancel_warning(void){
    unsigned mask=lock();
    if(player.priority==DECORATION && player.event==FX_SLEEP)silence();
    unlock(mask);
}
void sound_continuity(bool active){
    active=active && cfg.opt[SOUND] && a.low<3 && !a.off && !a.sleeping;
    if(!active && player.priority!=CARRIER)return;
    unsigned mask=lock();
    if(active){
        if(player.priority!=CARRIER){
            silence();
            player.priority=CARRIER;
            hal_volume(cfg.opt[SOUND]);
            hal_tone(3000);
            player.min_tone_ms=CONT_MIN_MS;
        }
        // A hit also cancels a pending release. Only the watchdog restarts.
        player.remaining_ms=CONT_TIMEOUT_MS;
    }else if(player.priority==CARRIER)silence();
    unlock(mask);
}
// Confirmed OPEN. A mode change or HOLD still uses the immediate hard stop.
void sound_continuity_open(void){
    unsigned mask=lock();
    if(player.priority==CARRIER){
        if(player.min_tone_ms)player.remaining_ms=player.min_tone_ms;
        else silence();
    }
    unlock(mask);
}
static void play_score(Sound event,const Score *s,unsigned priority){
    unsigned mask=lock();
    if(priority>=player.priority &&
       !(priority==ALARM && player.priority==ALARM && player.event==event)){
        player.priority=priority;
        player.event=event;
        player.next=s->notes;
        player.count=s->count;
        hal_volume(cfg.opt[SOUND]);
        next_note();
    }
    unlock(mask);
}
void sound_play(Sound event){
    if(event>=FX_DC_PULSE || !cfg.opt[SOUND] || a.low || (a.off && event!=FX_OFF))return;
    bool melody=event>=FX_ON;
    if(cfg.profile<(melody?AUDIO_MUSIC:AUDIO_A))return;
    if(event<=FX_LIMIT && !cfg.menu_fx)return;
    const Score *s=melody?&music[event-FX_ON]:&effects[event][cfg.profile==AUDIO_B];
    unsigned priority=melody || event<FX_SAVE?DECORATION:event==FX_SAVE?RESULT:ALARM;
    play_score(event,s,priority);
}
// ST2-Guard 01, same pitches and 5 ms units as the listening prototype.
static const MnTone dc_pulse[]={{1636,7},{1157,10},{0,11},{1636,7},{1092,13}};
static const Score dc_advisory=SCORE(dc_pulse);
void sound_cancel_guard_pulse(void){
    unsigned mask=lock();
    if(player.event==FX_DC_PULSE)silence();
    unlock(mask);
}
void sound_guard(bool trip){
    // Independent of menu clicks and music profiles. SOUND OFF still mutes.
    if(!cfg.opt[SOUND] || a.low>=3 || a.off || a.sleeping)return;
    if(trip)play_score(FX_FAIL,&effects[FX_FAIL][cfg.profile==AUDIO_B],ALARM);
    else if(cfg.dc_guard)play_score(FX_DC_PULSE,&dc_advisory,DECORATION);
}
