/* AT32F423CCU7 only. Byte offsets per AT32F423 RM Rev 2.03. */
#pragma once
#include "hal.h"

#define BIT(i) (1u << (i))
#define R32(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define CRM(r) R32(0x40023800u + (r))
#define SPI2(r) R32(0x40003800u + (r))
#define SPI3(r) R32(0x40003c00u + (r))
#define TMR1(r) R32(0x40010000u + (r))
#define TMR2(r) R32(0x40000000u + (r))
#define TMR3(r) R32(0x40000400u + (r))
#define TMR9(r) R32(0x40014000u + (r))
#define ADC(r) R32(0x40012000u + (r))
#define DAC(r) R32(0x40007400u + (r))
#define DMA(r) R32(0x40026000u + (r))
#define FLASH(r) R32(0x40023c00u + (r))

#define PA 0x40020000u
#define PB 0x40020400u
#define PC 0x40020800u
#define PF 0x40021400u

static inline void field(volatile uint32_t *r,unsigned shift,unsigned mask,unsigned value) {
    *r = (*r & ~(mask << shift)) | ((value & mask) << shift);
}
static inline void pin(uint32_t port,unsigned bit,bool state) {
    R32(port + (state ? 0x18 : 0x28)) = BIT(bit);
}
static inline bool get_pin(uint32_t port,unsigned bit) {
    return (R32(port + 0x10) & BIT(bit)) != 0;
}
enum { INPUT, OUT, AF, ANALOG };
enum { FLOATING, UP, DOWN };
void gpio(uint32_t port,unsigned bit,unsigned mode,unsigned pull,unsigned af);

static inline void spin(uint32_t n) {
    __asm volatile("1: subs %0,#1\nbne 1b" : "+r"(n) :: "cc","memory");
}
static inline bool wait_reg(volatile uint32_t *p,uint32_t mask,uint32_t want,uint32_t n) {
    do {
        if ((*p & mask) == want) return true;
    } while (--n);
    return false;
}
static inline uint32_t mask_irq(void) {
    uint32_t old;
    __asm volatile("mrs %0, primask\ncpsid i" : "=r"(old) :: "memory");
    return old;
}
static inline void unmask_irq(uint32_t old) {
    __asm volatile("msr primask,%0" :: "r"(old) : "memory");
}
