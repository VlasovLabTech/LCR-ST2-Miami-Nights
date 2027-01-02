#pragma once
#include "hal/hal.h"
#include "ui/ui.h"
#include "link.h"
#include "sound.h"

enum { SPEED, START, GRIP, LIGHT, SLEEP, POWER, CAL, ABOUT, RESET,
       METHOD, SOUND, INTRO, USB, BATTERY, RESTART, PROFILE, MENU_FX, DC_GUARD, SETTINGS_COUNT };
enum { NORMAL, EDIT, INFO, CONFIRM, CAL_LIST, CAL_PROMPT, CAL_RUN,
       CAL_OK, CAL_FAIL, CAL_TX, NOMINAL, DUAL, STATS, SAVE_FAIL, TOOL_LIST, TOOL_EDIT };
enum { CAL_OPEN=9, CAL_DC, CAL_WORK, CAL_RESERVE, CAL_SEND, CAL_ITEMS };
enum { LONG_KEY=32, DC_GUARD_TAG=0xd5 };
enum { DISPLAY_MS=200, KEYS_MS=10, MOTION_MS=250, USB_MS=100 };
enum { SPLASH_MS=3000, POWER_HOLD_MS=800, FAREWELL_MS=2000 };
enum { TIMER_CHOICES=5, CAL_TIMEOUT_MS=10000, SWEEP_TIMEOUT_MS=2000 };
enum { NOTICE_NONE, NOTICE_SLEEP, NOTICE_OFF };
enum { CHARGE_BRIGHT, CHARGE_DIM, CHARGE_DARK };
typedef struct {
    uint8_t minutes;
    const char *label;
} IdleInterval;
extern const IdleInterval sleep_times[TIMER_CHOICES], power_times[TIMER_CHOICES];
typedef struct {
    int16_t low,high,start,stop; // signed hundredths of a volt
    uint16_t hyst,limit;         // hundredths of a volt, ohms
    uint8_t delay,break_delay,first,once,repeat;
    // Former schema 5 padding. break_delay stays readable by 2.1.1.
    uint8_t contact_slow,contact_short,contact_options;
} ToolConfig;
enum { CONTACT_RETURN=1, CONTACT_FIXED=2 };
enum { Y_AUTO, Y_FIXED, Y_REL };
enum { TRACE_FREE, TRACE_LINES, TRACE_TRIGGER };
typedef struct {
    int16_t low,high; // fixed Y range in hundredths of a volt
    uint8_t window,axis,span,trace,watch,lpf; // OFF, LIGHT (5 ms), SOFT (10 ms)
} TrendConfig;
enum { READY, SEEK, ARMED, ACTIVE, DONE, PAUSED };
typedef struct {
    uint32_t events,since,duration;
    float base,peak,min,max;
    uint8_t phase,stable,have,side,last_side,open,pending,uncertain;
    float base_lo,base_hi,base_sum;
    uint8_t tenth;
} ToolRun;
typedef struct { uint8_t fi,level,left,right; } Tune;
enum { REMOTE_FN, REMOTE_VL, REMOTE_IQ, REMOTE_HYB };
typedef struct {
    uint32_t token,last;
    uint8_t saved_mode,fi,level,kind,gu,gi,speed;
    bool guard,contact;
} Remote;
/* Restarting a conversion must not restart the operation's timeout. */
typedef struct {
    uint32_t operation_at, capture_at, last_pair, last_result, last_good_d;
    uint32_t sequence, misses;
    bool have_pair;
} Acquisition;
typedef struct {
    uint32_t since;
    unsigned evidence;
    bool active, wait_release;
} VlSession;
typedef struct {
    uint32_t since;
    bool settling, opening, decided, passed;
    MeterResult accepted;
} SortSession;
typedef struct {
    uint8_t opt[PROFILE]; // preserve the 15-byte settings prefix of versions 1..3
    Tune tune[4];
    uint8_t sweep, level, sort, tolerance;
    uint8_t v_pref; // byte 35, bit 0 = RAW, bits 1..2 = local speed override
    uint16_t mantissa[3]; // nominal = m * 10^exp
    int8_t exponent[3];
    uint8_t user_cal,profile,menu_fx;
    MeterCal table;
    ToolConfig tools;
    _Alignas(4) TrendConfig trend;
    uint8_t dc_guard,dc_tag; // schema 5 tail padding
} Preferences;
typedef struct {
    uint8_t page,home,mode,focus,setting,dialog,choice,point;
    uint8_t held,sleeping,right,zero,off,low,external,charging;
    uint8_t source,dirty,refresh,stats_mode;
    uint8_t row,cal_rows,cal_n,sort_digit;
    uint16_t mv,nom;
    int8_t exp;
    uint32_t idle,boot_at,batt_at,low_at;
    uint32_t seq;
    uint32_t n,total,pass;
    float min,max,offset,sum,sum_aux;
    MeterResult live,rows[5];
    uint8_t row_ready[5];
    ToolRun run;
    int edit_value;
    uint8_t edit_row,step,blank,recording;
    Acquisition acquisition;
    VlSession vl;
    SortSession sort;
    bool save_warning;
    uint8_t notice, countdown, charge_screen;
    uint32_t last_external;
    Remote remote;
    bool guard_alerted; // trip ownership is independent of manual HOLD
    bool subdued; // display-only evidence, never sent to the meter or USB
    bool dc_chirped;
    int16_t held_dc_mv; // freeze the bias along with the reading on HAL_HOLD
    uint32_t dc_chirp_at;
    bool held_ac;
} State;
extern State a;
static inline bool panel_off(void){
    return a.sleeping || a.charge_screen==CHARGE_DARK;
}
extern Preferences cfg;
static inline bool voltage_raw(void){return cfg.v_pref&1;}
static inline unsigned active_speed(void){
    if(a.page==UI_VOLT && cfg.v_pref>=2)return (cfg.v_pref>>1)-1;
    return a.remote.token ? a.remote.speed : cfg.opt[SPEED];
}
static inline unsigned active_method(void){
    return a.remote.token ? a.remote.kind!=REMOTE_FN : cfg.opt[METHOD];
}
static inline bool remote_fixed(void){
    return a.remote.token && a.remote.kind>=REMOTE_IQ;
}
void remote_release(uint32_t now);
void remote_tick(uint32_t now);
void remote_restart(uint32_t now);
extern const uint8_t options[SETTINGS_COUNT];
extern const uint8_t settings_order[SETTINGS_COUNT];
unsigned setting_index(unsigned id);
static inline uint8_t *setting_ptr(unsigned id){
    if(id==DC_GUARD)return &cfg.dc_guard;
    return id==PROFILE?&cfg.profile:id==MENU_FX?&cfg.menu_fx:&cfg.opt[id];
}
extern volatile uint32_t ticks;
extern const char *const cal_names[CAL_ITEMS];
void defaults(void);
void load_config(void);
bool save_config(void);
bool supply_ready(void);
void choose_cal(void);
void cal_begin(uint32_t now);
void cal_feed(const MeterResult *v,uint32_t now);
void cal_finish(bool success);
void measure_start(uint32_t now);
bool measuring(void);
bool vl_consume(const MeterResult *v,uint32_t now);
void vl_gap(void);
bool sort_consume(const MeterResult *v,uint32_t now);
void sort_gap(void);
void app_event(unsigned key,uint32_t now);
void app_accept(const MeterResult *v,uint32_t now);
void app_view(UiView *);
bool display_poll(uint32_t now);
bool display_frame(const UiView *view,uint32_t now);
void app_init(uint32_t now);
void startup_page(uint32_t now);
void power_off(uint32_t now); // may remain on external power in charge-only mode
void app_tick(uint32_t now);
unsigned app_farewell(uint32_t now);
void app_keys(unsigned mask,uint32_t now);
void app_motion(uint32_t now);
void app_publish(uint32_t now);
void app_acquire(uint32_t now);
unsigned app_mode(void);
Tune app_tune(void);
float nominal(unsigned index);
float stored_nominal(unsigned index);
float tolerance(void);
float app_value(void);
bool valid_result(void);
static inline bool tool_page(void) { return a.page>=UI_WATCH && a.page<=UI_CONTACT; }
static inline bool monitoring(void) { return a.run.phase>=SEEK && a.run.phase<=ACTIVE; }
static inline bool reading(void) {
    return (a.page>=UI_LCR && a.page<=UI_SORT) || tool_page() || a.page==UI_TREND || a.page==UI_SCOPE;
}
void wave_begin(uint32_t now);
void wave_poll(uint32_t now);
void wave_reset(void);
int wave_option(unsigned id);
bool wave_option_set(unsigned id,int value,uint32_t now);
const char *wave_option_text(unsigned id,unsigned value);
void voltage_changed(uint32_t now);
bool trend_pending(void);
void wave_key(unsigned key,uint32_t now);
void wave_view(UiView *);
void wave_report(Report *);
bool wave_set(uint32_t base,uint32_t gain,uint32_t edge,uint32_t now);
void wave_reply(void);
extern const uint16_t trend_spans[10];
bool trend_sane(const TrendConfig *p);
void trend_begin(uint32_t now);
void trend_clock(uint32_t now);
void trend_sample(MeterResult *v,uint32_t now);
void trend_hold(uint32_t now);
void trend_configure(bool recenter);
void trend_gap(void);
void trend_key(unsigned key);
void trend_view(UiView *v);
void trend_report(Report *p);
unsigned watch_delay_ms(void);
void tool_sample(const MeterResult *v,uint32_t now);
void tool_gap(void);
float contact_limit(void);
void tool_stop(void);
void tool_control(unsigned key);
bool tool_sane(const ToolConfig *t);
void tool_view(UiView *v);
void tool_report(Report *p);
static inline unsigned opt(unsigned key) {
    return a.dialog==EDIT && a.setting==key ? a.choice : *setting_ptr(key);
}
static inline bool elapsed(uint32_t now,uint32_t since,uint32_t ms) { return now-since>=ms; }
