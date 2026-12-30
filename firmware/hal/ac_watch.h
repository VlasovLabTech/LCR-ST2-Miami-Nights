#pragma once
#include <stdint.h>
#include <stdbool.h>

// Classifier shared by the scope and the guard. The caller owns history.
typedef struct {
    uint64_t energy; // relative to ADC midscale, sum over all fast samples
    int32_t sum;
    uint16_t n,lo,hi,pad;
} AcMom;
typedef struct {
    const uint16_t *u,*i,*j;
    const AcMom *burst;
    uint32_t n,ref16,fi,level,gu,gi,shunt,opening,stamp;
} AcInput;
typedef struct {
    uint32_t stamp,turn,identity,ref16;
    int32_t anchor;
    int8_t direction;
    uint8_t history,valid;
} AcState;
typedef struct {
    int32_t mean_mv;
    uint32_t span,rms100,u_rms,i_rms,u_error,i_error,flags;
} AcResult;
enum { AC_SWING=1,AC_DISTORTION=2,AC_REVERSAL=4,AC_DETECTED=8,
       AC_CONTACT=16,AC_WIDE=32,AC_RAIL=64,AC_NO_J=128 };
void ac_accumulate(AcMom *,const uint16_t *,unsigned);
void ac_observe(const AcInput *,AcState *,AcResult *);
