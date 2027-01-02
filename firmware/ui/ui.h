#pragma once
#include <stdint.h>

/* Zero the whole struct before preparing a frame. All strings are UTF-8,
 * NUL-terminated. Ordinals and indexes are zero-based. */
enum { UI_OFF, UI_BOOT, UI_HOME, UI_LCR, UI_DIODE, UI_VOLT, UI_SWEEP,
       UI_SORT, UI_SETTINGS, UI_CHOICE, UI_BRIGHT, UI_ABOUT, UI_DIALOG,
       UI_WATCH, UI_TIMER, UI_CONTACT, UI_TREND, UI_TOOL_LIST, UI_SCOPE };
enum { PLOT_WIDTH=250, PLOT_HEIGHT=81, PLOT_HIGH=253, PLOT_LOW=254, PLOT_NONE=255 };
enum { TRACE_MINMAX, TRACE_AVG, TRACE_LIVE, TRACE_MODES };
typedef struct {
    /* Pixel positions relative to plot bounds. PLOT_NONE denotes a gap. */
    uint8_t top[PLOT_WIDTH],bottom[PLOT_WIDTH];
    uint8_t high,low,cursor,trigger,window,axis,trace,watch; // Scope reuses trace as its data-ready bit
    char scale[3][10];
} UiPlot;
enum { UI_SPEED, UI_START, UI_SIDE, UI_LIGHT, UI_SLEEP, UI_POWER,
       UI_CAL, UI_RESET, UI_INFO, UI_METHOD, UI_SOUND, UI_USB };
enum { SORT_FAIL, SORT_PASS, SORT_PENDING };
typedef struct {
    char name[18], value[16]; /* name only on choice screens */
    uint8_t icon;
} UiItem;
typedef struct {
    uint8_t page, selected, count, saved; /* for UI_CHOICE / UI_SETTINGS:
       first visible = ui_first(selected,count), supply 5 visible rows.
       Home uses selected only. UI_BRIGHT: selected=0..9. */
    uint8_t battery, charging, usb; /* percentage (255 unknown), booleans */
    uint8_t held, right, reversed; /* tips on right, electrical reversal */
    uint8_t focus, freq, level; /* focus 0..2 (3=TOL in UI_SORT, 3/4=time/Y in UI_SCOPE), freq 0=100 .. 4=100k,
                                  level 0=1V, 1=.6V, 2=.3V, 3=.1V */
    char mode[6];              /* AUTO R C L D V */
    char part;                 /* R C L or 0 */
    char value[12], unit[8];   /* 4 significant digits optimal. Empty
                                  unit selects text e.g. NO D, OPEN, BUSY */
    char label[2][8], field[2][24]; /* including SI units. D uses IF/IR
       with e.g. "1002µA", "~167µA". Sort uses NOM/TOL. */
    char status[12];           /* optional small badge below part e.g. ZERO */
    union {
        struct {
            char vr[8];        /* D only: reverse voltage paired with IR, e.g. 182mV */
            uint8_t if_alert;  /* Highlight phase of an insufficient forward current */
        };
        UiPlot plot;
        UiItem item[5];
        struct {
            char limits[25], count[15], duration[16], action[14];
            uint8_t ink, sound, find;
        } tool;
        char sweep[6][3][12];  /* include header row, omit Hz column.
                                  selected=0..4, 255=no highlight */
        struct {
            uint32_t total, pass;
            char deviation[14];  /* signed percentage including '%' */
            uint8_t ok;
        } sort;
        struct {
            char line1[31], line2[31], button[2][12]; /* UI_DIALOG,
                     selected=0/1. Blank buttons for notice screen */
            uint8_t danger; // high contrast EXT VOLT warning, no selectable actions
        } dialog;
    };
    char title[20];            /* UI_DIALOG / UI_CHOICE / UI_BRIGHT */
    uint8_t external;           /* VBUS, even if not charging or enumerated */
    uint8_t hyb;                /* live calibrated excitation owns both controls */
    uint8_t subdued;            /* muted manual R/C/L digits only */
    uint8_t dc_warn;            /* external voltage warning */
} UiView;

static inline unsigned ui_first(unsigned selected, unsigned count) {
    return count<=5 || selected<=2 ? 0 :
           selected+3>count ? count-5 : selected-2;
}

/* Provided by the board. Synchronous, native-endian RGB565. Board owns
 * MADCTL for grip rotation. x=0..319, y=0..171, 1<=n<=320-x.
 * Return zero on any transfer error. Only complete frames become valid. */
int ui_write_line(unsigned x, unsigned y, const uint16_t *pixels, unsigned n);
void ui_invalidate(void);     /* force full redraw after LCD re-init */
int ui_farewell(uint32_t pick); /* draw one complete frame, zero on decode error */
int ui_render(const UiView *view);
