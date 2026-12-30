#include "regs.h"
#include <string.h>

/* The only permitted destinations are pages 126 and 127. The linker's
   application limit is the first byte of page 126. No mass erase, option
   byte, protection, IAP, original configuration or calibration operations. */
#define FIRST 0x0803f000u
#define LIMIT 0x08040000u
#define SIZE 2048u
#define FLAGS 0x34u

static bool unlocked(void) {
    if ((TMR1(0)&1) || (TMR2(0)&1) || (FLASH(12)&1)) return false;
    hal_feed();
    if (FLASH(16)&0x80) {
        FLASH(4)=0x45670123;
        FLASH(4)=0xcdef89ab;
    }
    FLASH(12)=FLAGS;
    return !(FLASH(16)&0x80);
}

static bool done(void) {
    __asm volatile("dsb" ::: "memory");
    bool ok=wait_reg(&FLASH(12),1,0,1000000) && (FLASH(12)&FLAGS)==0x20;
    FLASH(12)=FLAGS;
    return ok;
}

bool hal_flash_erase(uint32_t addr) {
    if ((addr!=FIRST && addr!=FIRST+SIZE) || !unlocked()) return false;
    FLASH(16)=2;
    FLASH(20)=addr;
    FLASH(16)=0x42;
    bool ok=done();
    FLASH(16)=0x80;
    if (!ok) return false;
    for (unsigned j=0;j<SIZE;j+=4)
        if (R32(addr+j)!=UINT32_MAX) return false;
    return true;
}

bool hal_flash_write(uint32_t addr,const void *src,size_t bytes) {
    if (!src || !bytes || ((addr|bytes)&3) || addr<FIRST || addr>=LIMIT ||
        bytes>SIZE-(addr&(SIZE-1)) || !unlocked()) return false;
    bool ok=true;
    for (size_t j=0;j<bytes;j+=4) {
        uint32_t v;
        memcpy(&v,(const uint8_t *)src+j,4);
        if (R32(addr+j)!=UINT32_MAX) { ok=false; break; }
        if (v==UINT32_MAX) continue;
        FLASH(16)=1;
        R32(addr+j)=v;
        if (!done() || R32(addr+j)!=v) { ok=false; break; }
    }
    FLASH(16)=0x80;
    return ok;
}
