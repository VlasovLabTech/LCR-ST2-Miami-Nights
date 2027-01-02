#include "app.h"

static void pump(void){
    hal_feed();
    if(hal_guard_status() && !a.guard_alerted)app_acquire(ticks);
    if(!a.sleeping || a.external)link_poll(ticks);
    if(!a.sleeping)app_acquire(ticks);
}
int ui_write_line(unsigned x,unsigned y,const uint16_t *pixels,unsigned n){
    bool ok=hal_lcd(x,y,pixels,n);
    // Four LCD lines can outlast the 400 us CONTACT pair.
    if(!(y&3) || (a.page==UI_CONTACT && !cfg.tools.contact_slow))pump();
    return ok;
}
static bool sensed;
static void contact_poll(void){app_acquire(ticks);}
static void outputs(uint32_t now){
    bool right=opt(GRIP)?opt(GRIP)==2:sensed;
    if(a.right!=right){
        a.right=right;
        a.refresh=1;
    }
    link_set(a.page!=UI_DIALOG && a.external && (cfg.opt[USB] || a.dialog==CAL_TX),
             a.dialog==CAL_TX,now);
    if(!measuring() || app_mode()!=M_D || a.dialog!=NORMAL)sound_continuity(false);
}
void app_run(void){
    app_init(ticks);
    uint32_t scan=ticks-KEYS_MS,show=scan-DISPLAY_MS,send=show,grip_at=ticks;
    bool boot_drawn=false,can_draw=false;
    UiView frame;
    for(;;){
        pump();
        uint32_t now=ticks;
        if(elapsed(now,scan,KEYS_MS)){
            scan=now;
            app_keys(hal_keys(),now);
            app_tick(now);
            if(a.off){
                power_off(now);
                now=ticks;
            }
            outputs(now);
            can_draw=display_poll(now);
        }
        if(a.page!=UI_SWEEP && elapsed(now,send,a.page==UI_VOLT && voltage_raw() ? 20 : USB_MS)){
            if(!a.sleeping || a.external)app_publish(now);
            send=now;
        }
        if(can_draw && (a.refresh || elapsed(now,show,a.page==UI_SCOPE ? 100 : DISPLAY_MS))){
            a.refresh=0;
            show=now;
            app_view(&frame);
            if(!display_frame(&frame,now)){
                can_draw=false;
                continue;
            }
            if(frame.page==UI_BOOT && !boot_drawn){
                a.boot_at=ticks;
                if(cfg.opt[INTRO])sound_play(FX_ON);
            }
            boot_drawn=frame.page==UI_BOOT;
            continue;
        }
        // Lowest foreground priority. Acquisition IRQs remain enabled.
        if(elapsed(now,grip_at,MOTION_MS)){
            grip_at=now;
            // A whole bit-banged motion read can span several 400 us pairs.
            // Service the ADC only, never re-enter keys, I2C or the USB loop.
            sensed=a.page==UI_CONTACT && !cfg.tools.contact_slow && !a.sleeping ?
                hal_right_paced(contact_poll) : hal_right();
            if(hal_moved())app_motion(now);
            continue;
        }
        __asm volatile("wfi");
    }
}
