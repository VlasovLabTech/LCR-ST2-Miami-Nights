#pragma once
#include <stddef.h>
#include <stdint.h>
/* D30 only. Consecutive rows reuse the same 320-pixel scratch buffer.
   First row has no skips. All other runs match the old format. */
static inline int st2_decode_line(const uint8_t *src, size_t length, size_t *offset,
                                  const uint16_t *palette, uint16_t *line){
    unsigned x=0;
    size_t i=*offset;
    while(x<320){
        if(i>=length)return 0;
        unsigned c=src[i++],n=(c>>4)+1;
        if(n==16){
            if(i>=length)return 0;
            n=(c==255?1:16)+src[i++];
        }
        if(n>320-x)return 0;
        if(c==255){
            if(!*offset)return 0;
            x+=n;
        }else while(n--)line[x++]=palette[c&15];
    }
    *offset=i;
    return 1;
}
