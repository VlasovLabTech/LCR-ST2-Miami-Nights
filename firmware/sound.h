#pragma once
#include <stdbool.h>

enum { AUDIO_CONT, AUDIO_MUSIC, AUDIO_A, AUDIO_B };
typedef enum {
    FX_TICK, FX_MODE, FX_SELECT, FX_BACK, FX_UP, FX_DOWN, FX_ENABLE, FX_DISABLE,
    FX_LIMIT, FX_HOLD, FX_RESUME, FX_SLEEP, FX_WAKE, FX_SAVE, FX_BREAK,
    FX_PASS, FX_FAIL, FX_WATCH, FX_TIMER, FX_ON, FX_OFF, FX_DC_PULSE
} Sound;
void sound_play(Sound event);
void sound_guard(bool trip);
void sound_cancel_guard_pulse(void);
typedef enum { WARN_TICK, WARN_SLEEP, WARN_OFF } SoundWarning;
void sound_warning(SoundWarning cue);
void sound_cancel_warning(void);
void sound_stop(void);
void sound_continuity(bool active);
void sound_continuity_open(void);
void sound_tick(void); // SysTick, 1 ms
