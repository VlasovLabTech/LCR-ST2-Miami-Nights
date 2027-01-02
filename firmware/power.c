#include "app.h"

enum {
    CHARGE_DIM_MS=10000, CHARGE_OFF_MS=30000, UNPLUG_MS=100,
    SLEEP_NOTICE_MS=10000, FINAL_NOTICE_MS=3000
};

static void charging_screen(uint32_t now){
    // Keep cable presence and user activity independent. A charger can
    // change its status pins while the panel stays dark for hours.
    if(hal_vbus()){
        a.last_external=now;
        a.charging=hal_charging();
    }else if(elapsed(now,a.last_external,UNPLUG_MS))a.off=1;
    if(a.charge_screen==CHARGE_DARK)return;
    if(elapsed(now,a.idle,CHARGE_OFF_MS))a.charge_screen=CHARGE_DARK;
    else if(elapsed(now,a.idle,CHARGE_DIM_MS))a.charge_screen=CHARGE_DIM;
}

static void countdown(unsigned kind,unsigned ms){
    unsigned seconds=(ms+999)/1000;
    if(a.notice==kind && a.countdown==seconds)return;
    bool first=a.notice!=kind;
    if(kind==NOTICE_NONE)sound_cancel_warning();
    else if(ms<=FINAL_NOTICE_MS){
        // An awake power-off has its own full score with the farewell.
        // An already sleeping meter must stay dark and release on time.
        if(first || a.countdown>FINAL_NOTICE_MS/1000){
            if(kind==NOTICE_SLEEP)sound_warning(WARN_SLEEP);
            else if(a.sleeping)sound_warning(WARN_OFF);
        }
    }else if(first)sound_warning(WARN_TICK);
    a.notice=kind;
    a.countdown=seconds;
    if(!a.sleeping)a.refresh=1;
}

static void idle_notice(uint32_t now,unsigned sleep_ms,unsigned power_ms){
    unsigned idle=now-a.idle;
    if(power_ms && idle<power_ms){
        unsigned remaining=power_ms-idle;
        // When the deadlines coincide, show just one countdown.
        if(remaining<=FINAL_NOTICE_MS ||
           (sleep_ms==power_ms && remaining<=SLEEP_NOTICE_MS)){
            countdown(NOTICE_OFF,remaining);
            return;
        }
    }
    if(!a.sleeping && idle<sleep_ms && sleep_ms-idle<=SLEEP_NOTICE_MS){
        countdown(NOTICE_SLEEP,sleep_ms-idle);
        return;
    }
    countdown(NOTICE_NONE,0);
}

static void check_battery(uint32_t now){
    static const unsigned interval_ms[]={20000,40000,60000};
    bool external=hal_vbus();
    // PB9 and PA15 are charger status pins. A short gap between their
    // assertions used to tear down a live HID session and restart the ADC.
    // Keep an existing session only with recent frames and for a bounded
    // time since the last positive pin sample. Never infer a new supply.
    if(external)a.last_external=now;
    else if(a.external && !a.low && !elapsed(now,a.last_external,UNPLUG_MS) &&
            link_fresh_sof(now))external=true;
    if(a.external!=external){
        a.external=external;
        a.batt_at=now-60000;
        a.refresh=1;
    }
    a.charging=hal_charging();
    // Latch the warning even if removing the load lets the cell recover.
    if(a.low>=3 && !external){
        if(elapsed(now,a.low_at,2000))a.off=1;
        return;
    }
    unsigned period=a.low ? 250 : interval_ms[cfg.opt[BATTERY]];
    if(!elapsed(now,a.batt_at,period))return;

    a.mv=hal_battery_mv();
    // The battery uses the same ADC and restarts the pair schedule.
    // Never bridge a RETURN or time an uninterrupted pulse across this gap.
    if(a.page==UI_CONTACT && !cfg.tools.contact_slow)tool_gap();
    a.batt_at=now;
    a.refresh=1;
    if(a.mv<3600 && !external){
        sound_stop();
        if(++a.low==3){
            a.low_at=now;
            hal_stop();
            a.sleeping=0;
            a.blank=0;
            if(tool_page())tool_stop();
        }
    }else if(a.low){
        bool stopped=a.low>=3;
        a.low=0;
        if(stopped){
            a.idle=now;
            if(!a.held)a.live=(MeterResult){0};
            measure_start(now);
        }
    }
}

/* PA0 x2 can follow the external rail while the charger is powered.
 * The higher ceiling requires both the latched source and a fresh check
 * of the charger pins. USB data/host status is independent of power. */
bool supply_ready(void){
    if(a.low || a.mv<3600)return false;  // includes a failed ADC conversion
    if(a.mv<=4600)return true;
    return a.mv<=5250 && a.external && hal_vbus();
}

static void suspend_or_stop(uint32_t now){
    // Both deadlines use the last user activity, including motion. Sleep
    // itself never postpones the power latch release.
    unsigned sleep_ms=sleep_times[cfg.opt[SLEEP]].minutes*60000u;
    unsigned power_ms=power_times[cfg.opt[POWER]].minutes*60000u;
    bool recording=a.external && cfg.opt[USB] && link_recording();
    bool calibration=a.dialog==CAL_RUN || a.dialog==CAL_TX;
    bool watching=a.page==UI_TREND && cfg.trend.watch==TRACE_TRIGGER;
    bool busy=((monitoring() || watching) && !a.held) || calibration;
    if((a.sleeping && recording) || (a.recording && !recording))app_motion(now);
    a.recording=recording;
    if(busy && !recording)a.idle=now;

    if(busy || recording || a.low || a.off)countdown(NOTICE_NONE,0);
    else idle_notice(now,sleep_ms,power_ms);
    bool due=!calibration && sleep_ms && elapsed(now,a.idle,sleep_ms);
    if(!busy && !recording && power_ms && elapsed(now,a.idle,power_ms))a.off=1;
    if(!a.off){
        if(!due || a.sleeping)return;
        // A live PC recording requires acquisition. Only blank the backlight.
        if(recording){
            a.blank=1;
            return;
        }
    }

    hal_stop();
    sound_stop();
    if(a.off || a.dirty)a.mv=hal_battery_mv();
    if(a.dirty){
        a.save_warning=!save_config();
        a.dirty=a.save_warning;
    }
    if(a.off)return;

    a.sleeping=1;
    a.refresh=1;
    sort_gap();
    vl_gap();
    if(!a.held){
        a.live=(MeterResult){.mode=app_mode()};
        // The part may have changed while the tips were idle.
        if(a.vl.active){
            a.zero=0;
            a.n=0;
        }
        a.vl=(VlSession){0};
    }
}

void app_tick(uint32_t now){
    if(hal_guard_status() && !a.guard_alerted){app_acquire(now);return;}
    if(a.page==UI_DIALOG){
        charging_screen(now);
        return;
    }
    check_battery(now);
    remote_tick(now);
    if(a.low>=3)return;
    // At most one double pulse per second, including rapid reacquisition.
    bool advisory=cfg.dc_guard && a.page==UI_LCR && a.mode<=M_L &&
                  measuring() && hal_guard_warning();
    if(a.dc_chirped && elapsed(now,a.dc_chirp_at,1000))a.dc_chirped=false;
    if(advisory && !a.dc_chirped){
        a.dc_chirped=true;
        a.dc_chirp_at=now;
        sound_guard(false);
    }else if(a.dc_chirped && (!cfg.dc_guard || !cfg.opt[SOUND] || a.page!=UI_LCR ||
              a.mode>M_L || !measuring() || hal_guard_open()))sound_cancel_guard_pulse();
    // A normal falling edge lets the 240 ms double pulse finish.
    // The latched alarm preempts it in app_acquire().
    if(a.page==UI_BOOT && !a.low && elapsed(now,a.boot_at,SPLASH_MS)){
        sound_stop();
        startup_page(now);
        a.refresh=1;
    }
    if(a.page==UI_TREND && !a.held && !a.sleeping)trend_clock(now);
    if(a.dialog==CAL_RUN && elapsed(now,a.acquisition.operation_at,CAL_TIMEOUT_MS))
        cal_finish(false);
    suspend_or_stop(now);
}

unsigned app_farewell(uint32_t now){
    sound_stop();
    link_set(false,false,now);
    // Cable removal from the charging screen and protective stops go
    // straight to hal_off. Never persist a scene number or random seed.
    if(panel_off() || a.page==UI_DIALOG || !supply_ready())return 0;
    uint32_t x=hal_jitter() ^ now ^ (a.mv<<16) ^ a.seq;
    x^=x>>16;
    x*=0x7feb352du;
    x^=x>>15;
    x*=0x846ca68bu;
    x^=x>>16;
    if(!ui_farewell(x))return 0;
    hal_brightness(10*(cfg.opt[LIGHT]+1));
    sound_play(FX_OFF);
    return FAREWELL_MS;
}

void power_off(uint32_t now){
    unsigned hold_ms=app_farewell(now);
    uint32_t drawn=ticks;
    uint32_t edge=drawn;
    bool released=false;
    bool pressed=true;
    // The press that requested shutdown cannot also skip the farewell.
    while(!elapsed(ticks,drawn,hold_ms)){
        hal_feed();
        bool down=hal_keys()!=0;
        if(down!=pressed){
            edge=ticks;
            pressed=down;
        }
        if(elapsed(ticks,edge,20)){
            if(!pressed)released=true;
            else if(released)break;
        }
        __asm volatile("wfi");
    }
    sound_stop();
    if(a.page!=UI_DIALOG && !a.low && hal_vbus()){
        // Release the battery latch even when a cable keeps the MCU alive.
        // Only a new power press may start the meter and reassert PA9.
        hal_brightness(0);
        hal_power_hold(false);
        uint32_t at=ticks;
        a=(State){.page=UI_DIALOG,.charge_screen=CHARGE_DARK,
                  .external=1,.charging=hal_charging(),.last_external=at,.idle=at,
                  .right=a.right,.mv=a.mv,.source=a.source,
                  .dirty=a.dirty,.save_warning=a.save_warning};
        return;
    }
    hal_off();
    for(;;)__asm volatile("wfi");
}
