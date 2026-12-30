/* Single-threaded navigation. Events are emitted once on release or long press. */
#include "app.h"
#include "scope.h"
#include <string.h>

State a;
static const uint8_t pages[]={UI_LCR,UI_SWEEP,UI_SORT,UI_VOLT,UI_SETTINGS};
static unsigned wrap(int old,int step,int n){return (old+n+step)%n;}

static void reset_counts(void){
    a.n=0;
    a.total=0;
    a.pass=0;
    a.sort=(SortSession){0};
}
static void restart_meter(uint32_t now){
    reset_counts();
    a.vl=(VlSession){0};
    a.zero=0;
    a.held=0;
    a.row=0;
    a.live=(MeterResult){0};
    memset(a.row_ready,0,sizeof a.row_ready);
    measure_start(now);
}
void remote_restart(uint32_t now){
    a.focus=0;
    a.refresh=1;
    ++a.seq;
    restart_meter(now);
    app_publish(now);
}
static void open_page(unsigned page,uint32_t now){
    a.run=(ToolRun){0};
    // Stop DMA before Trend takes ownership of the shared measurement RAM.
    if(a.page==UI_SCOPE || page==UI_SCOPE || page==UI_TREND || a.page==UI_TREND){
        hal_stop();
        scope_cancel();
    }
    if(page==UI_SCOPE)wave_reset();
    a.page=page;
    if(page==UI_TREND)trend_begin(now);
    a.dialog=NORMAL;
    a.focus=a.held=0;
    restart_meter(now);
}
void startup_page(uint32_t now){
    unsigned k=cfg.opt[START];
    a.mode=M_R;
    a.home=k?k-1:0;
    open_page(k?pages[k-1]:UI_HOME,now);
}
void app_init(uint32_t now){
    a=(State){.idle=now,.boot_at=now,.last_external=now,.refresh=1};
    load_config();
    a.mv=hal_battery_mv();
    a.batt_at=now;
    a.external=hal_vbus();a.charging=hal_charging();
    a.low=(!a.external && a.mv<3600);
    /* A cable can cold-start this board. Never drive the tips just because
       the saved start page is a measurement. PA10 selects normal startup. */
    if(a.external && !(hal_keys()&HAL_HOLD))a.page=UI_DIALOG;
    else if(cfg.opt[INTRO] || a.low)a.page=UI_BOOT;
    else startup_page(now);
}
static void turn_nominal(int by) {
    unsigned digit=a.sort_digit;
    if(digit==3){
        static const int8_t minExp[]={-5,-14,-11},maxExp[]={5,-4,-1};
        if(a.exp+by>=minExp[cfg.sort-1] && a.exp+by<=maxExp[cfg.sort-1])a.exp+=by;
        else {sound_play(FX_LIMIT);return;}
    }else{
        int div=digit==0?100:digit==1?10:1;
        int old=a.nom/div%10;
        int n=digit?wrap(old,by,10):wrap(old-1,by,9)+1;
        a.nom+=(n-old)*div;
    }
    sound_play(by>0?FX_UP:FX_DOWN);
}
static void turn(int by,uint32_t now){
    Sound change=by>0?FX_UP:FX_DOWN;
    switch(a.dialog){
    case EDIT:
        if(a.setting==LIGHT && (a.choice+by<0 || a.choice+by>9)){
            sound_play(FX_LIMIT);return;
        }
        a.choice=wrap(a.choice,by,options[a.setting]);
        if(a.setting==LIGHT && (a.choice==0 || a.choice==9))change=FX_LIMIT;
        sound_play(a.setting==LIGHT || a.setting==SOUND || a.setting==SLEEP ||
                   a.setting==POWER || a.setting==BATTERY?change:FX_TICK);
        return;
    case CAL_LIST:a.point=wrap(a.point,by,CAL_ITEMS);sound_play(FX_TICK);return;
    case STATS:if(app_mode()!=M_D){a.choice^=1;sound_play(FX_TICK);}return;
    case CAL_PROMPT:case CONFIRM:a.choice^=1;sound_play(FX_TICK);return;
    case NOMINAL:turn_nominal(by);return;
    case NORMAL:break;
    default:return;
    }
    if(a.held)return;
    if(a.page==UI_SETTINGS){
        a.setting=settings_order[wrap(setting_index(a.setting),by,SETTINGS_COUNT)];
        sound_play(FX_TICK);return;
    }
    if(a.page==UI_HOME){a.home=wrap(a.home,by,5);sound_play(FX_TICK);return;}
    if(a.page==UI_SWEEP){
        if(a.focus)cfg.level=wrap(cfg.level,-by,4);
        else {cfg.sweep=1+wrap(cfg.sweep-1,by,3);change=FX_MODE;}
    }else if(a.page==UI_SORT){
        Tune *t=&cfg.tune[cfg.sort];
        if(a.focus==0)cfg.tolerance=wrap(cfg.tolerance,by,5);
        if(a.focus==1){cfg.sort=1+wrap(cfg.sort-1,by,3);change=FX_MODE;}
        if(a.focus==2)t->fi=wrap(t->fi,by,5);
        if(a.focus==3)t->level=wrap(t->level,-by,4);
    }else if(a.page==UI_LCR){
        if(!a.focus){
            a.mode=wrap(a.mode,by,5);
            restart_meter(now);
            sound_continuity(false);
            sound_play(FX_MODE);
            return;
        }
        if(a.mode>=M_D || a.vl.active)return;
        Tune *t=&cfg.tune[a.mode];
        if(a.focus==1)t->fi=wrap(t->fi,by,5);
        else t->level=wrap(t->level,-by,4);
    }else return;
    a.dirty=1;
    restart_meter(now);
    sound_play(change);
}
static void enter(uint32_t now){
    switch(a.dialog){
    case EDIT:
        *setting_ptr(a.setting)=a.choice;
        if(a.setting==DC_GUARD)cfg.dc_tag=DC_GUARD_TAG;
        a.dirty=1; a.dialog=NORMAL;
        if(a.setting==SOUND || a.setting==PROFILE || a.setting==MENU_FX)sound_stop();
        sound_play(a.setting==INTRO || a.setting==USB || a.setting==MENU_FX?
                   (a.choice?FX_ENABLE:FX_DISABLE):FX_SELECT);
        return;
    case CONFIRM:
        a.dialog=NORMAL;
        if(a.choice){
            sound_stop();
            if(a.setting==RESET){defaults();a.dirty=1;}
            a.setting=0;
            a.boot_at=now;
            if(cfg.opt[INTRO])open_page(UI_BOOT,now);
            else startup_page(now);
        }else sound_play(FX_BACK);
        return;
    case CAL_LIST:
        sound_play(FX_SELECT);
        a.choice=0;
        a.dialog=a.point==CAL_SEND ? CAL_TX:CAL_PROMPT;
        return;
    case CAL_PROMPT:
        if(!a.choice){a.dialog=CAL_LIST;sound_play(FX_BACK);return;}
        sound_play(FX_SELECT);
        if(a.point>=CAL_WORK){
            unsigned old=cfg.user_cal;
            cfg.user_cal=a.point==CAL_RESERVE?2:0;
            choose_cal();
            if(a.source!=(a.point==CAL_RESERVE?2:1)){
                cfg.user_cal=old;
                choose_cal();
                a.dialog=CAL_FAIL;
            }else{
                a.dirty=1;
                a.dialog=CAL_OK;
            }
        }else if(meter_table())cal_begin(now);
        else a.dialog=CAL_FAIL;
        return;
    case CAL_RUN:return;
    case CAL_OK:case CAL_FAIL:case CAL_TX:a.dialog=CAL_LIST;sound_play(FX_BACK);return;
    case NOMINAL:
        sound_play(FX_SELECT);
        if(++a.sort_digit==4){
            cfg.mantissa[cfg.sort-1]=a.nom;cfg.exponent[cfg.sort-1]=a.exp;
            a.dialog=NORMAL;
            a.dirty=1;
            restart_meter(now);
        }
        return;
    case DUAL:a.dialog=STATS;a.choice=0;sound_play(FX_SELECT);return;
    case STATS:
        if(a.choice && a.page!=UI_SORT && app_mode()!=M_D){
            if(a.zero)a.zero=0;
            else if(a.live.status==M_OK){
                a.zero=1;a.offset=a.live.value;
                a.stats_mode=a.live.mode;
            }else return;
        }
        sound_play(a.choice?(a.zero?FX_ENABLE:FX_DISABLE):FX_SELECT);
        reset_counts();a.dialog=NORMAL;
        return;
    case NORMAL:break;
    default:a.dialog=NORMAL;sound_play(FX_BACK);return;
    }
    if(a.page==UI_HOME)open_page(pages[a.home],now);
    else if(a.page==UI_SETTINGS){
        a.choice=*setting_ptr(a.setting);
        if(options[a.setting])a.dialog=EDIT;
        else if(a.setting==CAL)a.dialog=CAL_LIST;
        else if(a.setting==ABOUT)a.dialog=INFO;
        else {a.dialog=CONFIRM;a.choice=0;}
    }else if(!a.held){
        if(a.page==UI_LCR && a.vl.active){
            sound_play(FX_LIMIT);
            return;
        }
        if(a.page==UI_LCR && a.mode!=M_D)a.focus=(a.focus+1)%3;
        else if(a.page==UI_SWEEP)a.focus^=2;
        else if(a.page==UI_SORT)a.focus=(a.focus+1)%4;
        else return;
    }else return;
    sound_play(FX_SELECT);
}
static void back(uint32_t now){
    if(a.dialog==CAL_RUN){hal_stop();a.dialog=CAL_LIST;}
    else if(a.dialog==CAL_PROMPT || a.dialog==CAL_TX ||
            a.dialog==CAL_OK || a.dialog==CAL_FAIL)a.dialog=CAL_LIST;
    else if(a.dialog)a.dialog=NORMAL;
    else if(a.focus && !a.held)a.focus=0;
    else open_page(UI_HOME,now);
}
void app_motion(uint32_t now){
    a.idle=now;
    if(a.notice){
        a.notice=NOTICE_NONE;
        a.countdown=0;
        sound_cancel_warning();
        a.refresh=1;
    }
    if(a.page==UI_DIALOG){
        if(a.charge_screen!=CHARGE_BRIGHT)a.refresh=1;
        a.charge_screen=CHARGE_BRIGHT;
        return;
    }
    if(!a.sleeping && !a.blank)return;
    bool woke=a.sleeping;
    bool restart=woke && !a.held;
    a.sleeping=a.blank=0;
    a.refresh=1;
    ui_invalidate();
    if(restart){
        a.live=(MeterResult){0};
        measure_start(now);
    }
    if(woke)sound_play(FX_WAKE);
}
void voltage_changed(uint32_t now){
    scope_cancel();
    a.dirty=1;
    restart_meter(now);
}

// Same left/right mode selector as LCR. Short MENU still reaches the
// existing voltage tools in the original order; long MENU returns Home.
static bool voltage_key(unsigned key,uint32_t now){
    static const uint8_t family[]={UI_VOLT,UI_SCOPE,UI_TREND,UI_WATCH,UI_TIMER};
    unsigned index=0;
    while(index<sizeof family && family[index]!=a.page)index++;
    if(index==sizeof family || a.dialog!=NORMAL || a.held)return false;
    bool turn=key==HAL_NEXT || key==HAL_PREV;
    int by=key==HAL_NEXT?1:-1;
    if(turn && !a.focus){
        if(monitoring() || (a.page==UI_TREND && trend_pending())){
            sound_play(FX_LIMIT);return true;
        }
        open_page(family[wrap(index,by,sizeof family)],now);
        sound_play(FX_MODE);return true;
    }
    if(key==HAL_MENU && a.focus){
        a.focus=0;sound_play(FX_BACK);return true;
    }
    if(a.page==UI_TREND || tool_page())return false;
    if(key==(HAL_CENTER|LONG_KEY)){
        tool_control(key);return true;
    }
    if(a.page==UI_SCOPE)return false;
    if(key==HAL_CENTER){
        a.focus=(a.focus+1)%(voltage_raw()?2:3);
        sound_play(FX_TICK);return true;
    }
    if(turn){
        if(a.focus==1)cfg.v_pref^=1;
        else cfg.v_pref=wrap(cfg.v_pref>>1,by,4)<<1;
        voltage_changed(now);
        sound_play(FX_MODE);return true;
    }
    return false;
}
void app_event(unsigned key,uint32_t now){
    a.idle=now;a.refresh=1;
    // Do not let a key already in flight dismiss a new trip.
    if(hal_guard_status() && !a.guard_alerted){app_acquire(now);return;}
    if(a.remote.token){
        remote_release(now);
        if(key!=(HAL_HOLD|LONG_KEY))return;
    }
    if(a.page==UI_DIALOG){
        app_motion(now);
        if((key&~LONG_KEY)==HAL_HOLD){
            hal_power_hold(true);
            a.batt_at=now-60000; // refresh PA0 on return to the application
            a.boot_at=now;
            if(cfg.opt[INTRO])open_page(UI_BOOT,now);
            else startup_page(now);
        }
        return;
    }
    if(a.low>=3)return;
    if(key==(HAL_HOLD|LONG_KEY)){sound_stop();a.off=1;return;}
    if(a.sleeping || a.blank || a.notice){app_motion(now);return;}
    if(hal_guard_status()){
        // Acknowledge to the menu only. No key can restart into live tips.
        if((key&~LONG_KEY)==HAL_MENU){
            hal_stop();
            hal_guard_ack();
            a.guard_alerted=false;
            open_page(UI_HOME,now);
            sound_play(FX_BACK);
        }
        return;
    }
    if(a.save_warning){a.save_warning=false;return;}
    if(a.page==UI_BOOT){sound_stop();if(!a.low)startup_page(now);return;}
    if((a.dialog==TOOL_LIST || a.dialog==TOOL_EDIT) && key!=(HAL_MENU|LONG_KEY)){
        tool_control(key);return;
    }
    if(voltage_key(key,now))return;
    if(key==HAL_MENU && !a.dialog){
        unsigned page=a.page==UI_SCOPE?UI_VOLT:a.page==UI_VOLT?UI_TREND:a.page==UI_TREND?UI_WATCH:
            a.page==UI_WATCH?UI_TIMER:a.page==UI_TIMER?UI_VOLT:
            a.page==UI_LCR && a.mode==M_D?UI_CONTACT:a.page==UI_CONTACT?UI_LCR:0;
        if(page){
            sound_continuity(false);
            open_page(page,now);sound_play(FX_MODE);return;
        }
    }
    if(key==HAL_MENU){back(now);sound_play(FX_BACK);return;}
    if(key==(HAL_MENU|LONG_KEY)){
        sound_continuity(false);
        if(a.page==UI_HOME){a.home=4;open_page(UI_SETTINGS,now);sound_play(FX_SELECT);}
        else {open_page(UI_HOME,now);sound_play(FX_BACK);}
        return;
    }
    if(key==HAL_HOLD && reading() && !a.dialog){
        if(a.page==UI_SCOPE && !a.held && !a.n){sound_play(FX_LIMIT);return;}
        a.held^=1;
        a.held_dc_mv=a.held && a.page==UI_LCR && a.mode<=M_L ? hal_guard_warning() : 0;
        a.held_ac=a.held_dc_mv && hal_guard_ac();
        if(a.page==UI_TREND)trend_hold(now);
        if(a.held){
            if(a.page==UI_SCOPE)wave_reply();
            // A pause cannot establish a crossing. Preserve completed
            // events, never include the time held in a measured duration.
            if(tool_page())tool_gap();
            hal_stop();
            sound_continuity(false);
        }else{
            a.live=(MeterResult){.mode=app_mode()};
            measure_start(now);
        }
        sound_play(a.held?FX_HOLD:FX_RESUME);
        return;
    }
    if(a.page==UI_SCOPE){wave_key(key,now);return;}
    if(a.page==UI_TREND){trend_key(key);return;}
    if(tool_page()){if(!a.held)tool_control(key);return;}
    if(key==HAL_CENTER){enter(now);return;}
    if(key==HAL_PREV || key==HAL_NEXT){turn(key==HAL_NEXT?1:-1,now);return;}
    if(!reading() || a.held || a.dialog)return;
    if(key==(HAL_CENTER|LONG_KEY)){
        a.choice=0;
        if(a.page==UI_SORT){
            a.nom=cfg.mantissa[cfg.sort-1];a.exp=cfg.exponent[cfg.sort-1];
            a.sort_digit=0;a.dialog=NOMINAL;
        }else if(a.page==UI_LCR && a.mode!=M_D)a.dialog=DUAL;
        else if(a.page!=UI_SWEEP)a.dialog=STATS;
        if(a.dialog)sound_play(FX_SELECT);
    }else if(a.page==UI_LCR && a.mode!=M_D){
        Tune *t=&cfg.tune[a.mode];
        if(key==(HAL_NEXT|LONG_KEY))t->right=(t->right+1)%4;
        if(key==(HAL_PREV|LONG_KEY))t->left=(t->left+1)%4;
        a.dirty=1;
        sound_play(FX_MODE);
    }
}
void app_keys(unsigned mask,uint32_t now){
    static unsigned raw,stable,key;
    static uint32_t edge,down;
    static bool consumed=true,wake_hold;
    if(raw!=mask){edge=now;raw=mask;return;}
    if(!elapsed(now,edge,18))return;
    if(stable!=raw){
        wake_hold=false;
        unsigned old=stable;stable=raw;
        if(!stable){
            if(!consumed && old)app_event(key,now);
            consumed=false;
            return;
        }
        if(old || (raw&(raw-1))){consumed=true;return;}
        key=stable;
        if(a.right && (key==HAL_NEXT || key==HAL_PREV))key^=HAL_PREV|HAL_NEXT;
        down=now;
        if(a.page==UI_BOOT || a.sleeping || a.blank || a.notice){
            wake_hold=!consumed && key==HAL_HOLD && (a.sleeping || a.blank || a.notice);
            if(!consumed)app_event(key,now);
            consumed=true;
        }
    }
    if(!stable){consumed=false;return;}
    if((!consumed || wake_hold) && elapsed(now,down,key==HAL_HOLD?POWER_HOLD_MS:1000)){
        wake_hold=false;
        consumed=true;
        app_event(key|LONG_KEY,now);
    }
}
