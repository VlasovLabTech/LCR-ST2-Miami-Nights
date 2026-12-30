#include "app.h"

/* SPI2 belongs to the foreground. All panel waits and retries are scheduled
 * here so the foreground can still service inputs, acquisition and USB. */
enum PanelPhase { READY_TO_DRAW, ASLEEP, WAKING, UNKNOWN };
enum { LCD_WAKE_MS=120, LCD_SLEEP_MS=5 };
static struct {
    enum PanelPhase phase;
    uint32_t changed_at, failed_at;
    bool retry, right, visible;
} panel;

static void backlight(void){
    unsigned level=10*(opt(LIGHT)+1);
    if(a.page==UI_DIALOG)level=a.charge_screen==CHARGE_DIM ? 10 : 30;
    hal_brightness(panel.visible && !a.blank && !panel_off() ? level : 0);
}

static bool failed(uint32_t now){
    panel.visible=false;
    panel.retry=true;
    panel.failed_at=now;
    ui_invalidate();
    backlight();
    return false;
}

bool display_poll(uint32_t now){
    if(panel_off() || a.blank)panel.visible=false;
    backlight();
    if(panel.retry && !elapsed(now,panel.failed_at,DISPLAY_MS))return false;
    panel.retry=false;

    if(panel.phase==WAKING && !elapsed(now,panel.changed_at,LCD_WAKE_MS))return false;
    if(panel_off()){
        if(panel.phase!=ASLEEP){
            ui_invalidate();
            panel.phase=UNKNOWN; // a failed sequence may still have sent DISP OFF
            if(!hal_lcd_sleep())return failed(now);
            panel.phase=ASLEEP;
            panel.changed_at=now;
        }
        return false;
    }
    if(panel.phase==ASLEEP || panel.phase==UNKNOWN){
        if(panel.phase==ASLEEP && !elapsed(now,panel.changed_at,LCD_SLEEP_MS))return false;
        if(!hal_lcd_wake())return failed(now);
        panel.phase=WAKING;
        panel.changed_at=now;
        return false;
    }
    if(panel.phase==WAKING || panel.right!=a.right){
        if(!hal_rotate(a.right))return failed(now);
        if(panel.phase==WAKING && !hal_lcd_on())return failed(now);
        panel.phase=READY_TO_DRAW;
        panel.right=a.right;
        ui_invalidate();
    }
    if(!panel.visible && !a.blank)a.refresh=1;
    return !a.blank;
}

bool display_frame(const UiView *view,uint32_t now){
    if(!ui_render(view))return failed(now);
    // Never reveal old panel RAM at wake, even if the redraw had to retry.
    panel.visible=true;
    backlight();
    return true;
}
