/* Include one mn_face_X.h before this header. C99, no heap, no display I/O.
   Each scanline uses color indices. Convert through mn_palette on transfer. */
#pragma once
#include "mn_assets.h"
#ifndef MN_FACE
#error "Include one mn_face_X.h first"
#endif

/* Call with pos=0, row[320]={0} at y=0. Preserve row across calls.
   A nonzero return is the next stream offset. Zero indicates invalid data.
   Use the packed row for the next call, never the composited LCD row. */
static inline unsigned mn_atlas_next(unsigned pos, uint8_t row[320]) {
    unsigned x = 0;
    while (x < 320) {
        if (pos >= sizeof mn_atlas) return 0;
        unsigned b = mn_atlas[pos++], n = 1u + (b >> 4);
        if (n == 16) {
            if (pos >= sizeof mn_atlas) return 0;
            unsigned extra = mn_atlas[pos++];
            n = b == 255 ? extra + 1u : n + extra;
        }
        if (n > 320 - x) return 0;
        if (b == 255) x += n;
        else while (n--) row[x++] = b & 15;
    }
    return pos;
}

/* Index lookup for small type. Input is a Unicode scalar, not a UTF-8 byte.
   Cache once per text update. Unknown symbols render as question marks. */
static inline const uint8_t *mn_lookup(unsigned cp) {
    unsigned fallback = 0;
    for (unsigned i=0; i<sizeof mn_codepoint/sizeof mn_codepoint[0]; ++i) {
        if (mn_codepoint[i] == cp) return mn_small + 7*i;
        if (mn_codepoint[i] == '?') fallback = i;
    }
    return mn_small + 7*fallback;
}

/* 17 px secondary text. The caller reserves 11 px, or 5 for a point.
   Advance 13 for ordinary glyphs, 7 for a point or space. */
static inline void mn_small_line(uint8_t *dst, const uint8_t *glyph,
                                 unsigned y, unsigned point, uint8_t ink) {
    if (y >= 17) return;
    unsigned bits = glyph[y<3?0:y<5?1:y<7?2:y<10?3:y<12?4:y<14?5:6];
    for (unsigned i=point?1u:0u; i<5; ++i) {
        if (bits & (16u>>i)) {
            unsigned x = 2*i - (point?2u:0u);
            dst[x]=dst[x+1]=dst[x+2]=ink;
        }
    }
}

/* Each digit uses a one-bit mask. Select its foreground once per LCD row.
   Define MN_SOLID_INK before inclusion to benchmark the same masks in cream. */
#if MN_FACE != 'D'
#error "Expected Overdrive"
#endif
#if !defined(MN_SOLID_INK)
#define MN_BANDS 1
#endif
static inline uint8_t mn_ink(unsigned y) {
#ifdef MN_BANDS
    return y<26?10:y<40?9:y<54?8:y<66?7:6;
#else
    (void)y;
    return 10;
#endif
}

static inline const uint8_t *mn_row_bits(unsigned d, unsigned y) {
    return y<MN_HEIGHT ? mn_rows+mn_index[d*MN_HEIGHT+y]*6 : mn_rows;
}

/* dst must be cleared or contain a background. y is relative to the digit top.
   d=0..9, 10 for point. Width 8*u (point 2*u), u=5 or 6. */
static inline void mn_tinted_line(uint8_t *dst, unsigned d, unsigned y, unsigned u, uint8_t ink) {
    if ((u!=5 && u!=6) || d>10 || y>=MN_HEIGHT+4) return;
    if (d==10) {
        if (y<MN_HEIGHT-12) return;
#ifdef MN_BANDS
        ink=7;
#endif
        if (y>=MN_HEIGHT) ink=3;
        for (unsigned x=0;x<2*u;x++) dst[x]=ink;
        return;
    }
    const uint8_t *fg=mn_row_bits(d,y), *sh=mn_row_bits(d,y-4u);
    for (unsigned i=0; i<8*u; ++i) {
        unsigned x=u==6 ? i : (6*i+3)/5;
        unsigned bit=128u>>(x&7u);
        if (y<MN_HEIGHT && (fg[x>>3]&bit)) dst[i]=ink;
        else if (y>=4 && (sh[x>>3]&bit)) dst[i]=3;
    }
}

static inline void mn_digit_line(uint8_t *dst, unsigned d, unsigned y, unsigned u) {
    mn_tinted_line(dst,d,y,u,mn_ink(y));
}

/* One call for the whole field per scanline. Pass values 0..10, not ASCII.
   Output width = (9*digits + 4*points - 1)*u. Render MN_HEIGHT+4 rows. */
static inline void mn_number_line(uint8_t *dst, const uint8_t *glyphs, unsigned count,
                                  unsigned y, unsigned u) {
    const uint8_t ink=mn_ink(y);
    for (unsigned i=0;i<count;i++) {
        const unsigned d=glyphs[i];
        mn_tinted_line(dst,d,y,u,ink);
        if (i+1<count) dst+=(d==10?4:9)*u;
    }
}
