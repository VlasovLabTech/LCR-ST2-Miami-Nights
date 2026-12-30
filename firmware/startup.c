#include <stdint.h>
#include "hal/hal.h"
#include "sound.h"
#define REG(a) (*(volatile uint32_t *)(a))
extern uint32_t _load[], _data[], _edata[], _bss[], _end[];
void Reset_Handler(void);
void app_run(void) __attribute__((noreturn));
volatile uint32_t ticks;
void SysTick_Handler(void) { ++ticks; sound_tick(); }

static void fault(void) {
    __asm volatile("cpsid i");
    REG(0xe000ed0c) = 0x05fa0004; /* AIRCR.SYSRESETREQ */
    for (;;) __asm volatile("wfi");
}

/* Kept inside the loader's range check. The FNIRSI epilogue pops
 * four words after loading MSP. Reload MSP before using the stack. */
__attribute__((section(".vectors"), used))
const uintptr_t vectors[120] = {
    0x2000be08, (uintptr_t)Reset_Handler,
    [2 ... 14]=(uintptr_t)fault, [15]=(uintptr_t)SysTick_Handler,
    [16 ... 26]=(uintptr_t)fault, [27]=(uintptr_t)DMA1_Channel1_IRQHandler,
    [28 ... 119]=(uintptr_t)fault
};

__attribute__((naked,used,section(".text.reset")))
void Reset_Handler(void) {
    __asm volatile(
        "cpsid i\n"
        "movs r0,#0\n"
        "msr control,r0\n"
        "msr basepri,r0\n"
        "msr faultmask,r0\n"
        "isb\n"
        "ldr r0,=_stack\n"
        "msr msp,r0\n"
        "b st2_init\n");
}

__attribute__((used,noreturn))
void st2_init(void) {
    REG(0xe000e010) = 0;
    REG(0xe000ed04) = (1u<<25)|(1u<<27); // clear SysTick / PendSV
    for (unsigned j=0; j<4; ++j) {
        REG(0xe000e180+4*j) = ~0u;
        REG(0xe000e280+4*j) = ~0u;
    }
    REG(0xe000ed08) = (uintptr_t)vectors;
    REG(0xe000ed88) |= 15u<<20;
    __asm volatile("dsb\n isb" ::: "memory");
    uint32_t *from=_load;
    for (uint32_t *p=_data;p<_edata;) *p++=*from++;
    for (uint32_t *p=_bss;p<_end;) *p++=0;
    if (!hal_init()) fault();
    REG(0xe000ed20) |= 0xf0000000; // SysTick lower priority than DMA
    REG(0xe000e014) = HAL_HZ/1000-1;
    REG(0xe000e018) = 0;
    REG(0xe000e010) = 7;
    __asm volatile("cpsie i" ::: "memory");
    app_run();
}
