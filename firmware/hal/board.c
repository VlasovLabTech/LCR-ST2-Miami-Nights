#include "regs.h"

void gpio(uint32_t port,unsigned bit,unsigned mode,unsigned pull,unsigned af) {
    if (mode == AF)
        field(&R32(port + 0x20 + (bit/8)*4),4*(bit%8),15,af);
    field(&R32(port+4),bit,1,port==PB && (bit==10 || bit==11)); // I2C open drain
    field(&R32(port+8),2*bit,3,1);
    field(&R32(port+12),2*bit,3,pull);
    field(&R32(port),2*bit,3,mode);
}

void hal_feed(void) { R32(0x40003000u) = 0xaaaa; }

static bool clocks(void) {
    /* Start from either reset or the bootloader's clock tree. Pull up
       the power latch before the oscillator and LCD waits. */
    CRM(0x30) |= 0x27;
    (void)CRM(0x30);
    pin(PA,9,1);
    gpio(PA,9,OUT,UP,0);
    CRM(0) |= 1;
    if (!wait_reg(&CRM(0),2,2,100000)) return false;
    CRM(0xa4) |= 0x30; // auto step
    CRM(8) &= ~3u;
    if (!wait_reg(&CRM(8),12,0,100000)) return false;
    CRM(0) &= ~BIT(24);
    if (!wait_reg(&CRM(0),BIT(25),0,100000)) return false;
    FLASH(0) = 0x154;
    CRM(0x40) |= BIT(28);
    (void)CRM(0x40);
    R32(0x40007010u) |= 3;
    CRM(0x74) |= 1;
    if (!wait_reg(&CRM(0x74),2,2,100000)) return false;
    // RM §4.2 HICKDIV sequence. HICK/6 feeds PLL, 48 MHz available to USB.
    field(&CRM(0xa4),16,7,4);
    spin(64);
    CRM(0xa0) |= BIT(14);
    CRM(0xa0) = 0xf5000;
    CRM(0xa0) = 0xf1000;
    CRM(0xa4) = 0x3d;
    CRM(4) = 0x11201;  // 8 MHz ×72 /2, SCLK = PLL /2
    CRM(8) = 0x40001000; // APB1 /2
    CRM(0) |= BIT(24);
    if (!wait_reg(&CRM(0),BIT(25),BIT(25),100000)) return false;
    CRM(8) |= 2;
    if (!wait_reg(&CRM(8),12,8,100000)) return false;
    CRM(0xa4) &= ~0x30u;
    // Disable inherited OTG and ACC before the application attaches.
    CRM(0x14) |= BIT(7);
    CRM(0x14) &= ~BIT(7);
    CRM(0x34) &= ~BIT(7);
    CRM(0x44) &= ~BIT(29);
    const uint32_t apb1 = BIT(29)|BIT(15)|BIT(14)|3; // DAC, SPI3/2, TMR3/2
    const uint32_t apb2 = BIT(16)|BIT(14)|BIT(8)|1; // TMR9, SCFG, ADC, TMR1
    CRM(0x40) |= apb1;
    CRM(0x44) |= apb2;
    CRM(0x30) |= BIT(22); // DMA1
    CRM(0x20) |= apb1;
    CRM(0x24) |= apb2;
    CRM(0x20) &= ~apb1;
    CRM(0x24) &= ~apb2;
    (void)CRM(0x24);
    return true;
}

unsigned hal_keys(void) {
    return (!get_pin(PC,13) ? HAL_PREV : 0u) |
           (!get_pin(PF,1) ? HAL_NEXT : 0u) |
           (!get_pin(PF,0) ? HAL_CENTER : 0u) |
           (!get_pin(PA,10) ? HAL_HOLD : 0u) |
           (!get_pin(PB,8) ? HAL_MENU : 0u);
}
bool hal_charging(void) { return !get_pin(PB,9); }
bool hal_vbus(void) { return hal_charging() || !get_pin(PA,15); }
void hal_power_hold(bool enabled) { pin(PA,9,enabled); }

/* TMR9 ch2 PA3, 2 kHz. Map the stock duty envelope 9..49% onto
   the ten selectable steps. Force a real zero when blanked. */
void hal_brightness(unsigned pct) {
    if (pct > 100) pct = 100;
    TMR9(0x38) = pct ? 9 + ((pct > 10 ? pct-10 : 0)*40 + 45)/90 : 0;
    TMR9(0) = pct ? 1 : 0;
}

void hal_volume(unsigned step) {
    TMR3(0x34) = step && step<=10 ? 5*step-1 : 0;
}

void hal_pitch(unsigned divider) {
    TMR3(0x20) = 2;
    TMR3(0) = 0;
    if (divider) {
        TMR3(0x28) = divider - 1;
        TMR3(0x14) = 1;
        TMR3(0x20) = 3;
        TMR3(0) = 1;
    }
}

void hal_tone(unsigned hz) {
    hal_pitch(hz>=30 && hz<=20000 ? (HAL_HZ/100 + hz/2)/hz : 0);
}

static void pwm(void) {
    TMR9(0x28) = 719;
    TMR9(0x2c) = 99;
    TMR9(0x18) = 0x6000;
    TMR9(0x20) = 0x30;
    TMR9(0x44) = 0x8000;
    hal_brightness(0);
    TMR9(0x14) = 1;
    gpio(PA,3,AF,FLOATING,3);
    TMR3(0x2c) = 99;
    TMR3(0x18) = 0x60;
    TMR3(0x34) = 24;
    TMR3(0x20) = 2;
    TMR3(0) = 0;
    gpio(PB,4,AF,FLOATING,2);
}

/* Both board variants use a software I2C master on PB10/PB11. Only
   transactions from 1.5.5 are used. A missing ACK preserves the grip. */
#define SCL 10
#define SDA 11
static uint8_t sensor;
static void (*motion_service)(void);
static HalMotion motion;
HalMotion hal_motion(void) { return motion; }
static void i2c_pin(unsigned bit,bool v) {
    pin(PB,bit,v);
    spin(180);
}
static void i2c_start(void) {
    i2c_pin(SDA,1); i2c_pin(SCL,1); i2c_pin(SDA,0); i2c_pin(SCL,0);
}
static void i2c_stop(void) {
    i2c_pin(SDA,0); i2c_pin(SCL,1); i2c_pin(SDA,1);
}
static bool i2c_bit(bool out) {
    i2c_pin(SDA,out);
    i2c_pin(SCL,1);
    bool in = get_pin(PB,SDA);
    i2c_pin(SCL,0);
    return in;
}
static bool send_byte(uint8_t v) {
    for (unsigned m=128;m;m>>=1) i2c_bit((v & m)!=0);
    bool ok=!i2c_bit(1);
    if(motion_service)motion_service();
    return ok;
}
static bool sensor_write(uint8_t reg,uint8_t v) {
    i2c_start();
    bool ok = send_byte(sensor) && send_byte(reg) && send_byte(v);
    i2c_stop();
    return ok;
}
static bool sensor_read(uint8_t reg,uint8_t *p,unsigned n) {
    i2c_start();
    bool ok = send_byte(sensor) && send_byte(reg);
    if (ok) {
        i2c_start();
        ok = send_byte(sensor|1);
    }
    if (ok) {
        while (n--) {
            unsigned x=0;
            for (unsigned b=0;b<8;++b) x = 2*x + i2c_bit(1);
            *p++ = x;
            i2c_bit(n==0);
            if(motion_service)motion_service();
        }
    }
    i2c_stop();
    return ok;
}
static void sensor_init(void) {
    sensor=0;
    pin(PB,SDA,1);
    pin(PB,SCL,1);
    gpio(PB,SCL,OUT,UP,0);
    gpio(PB,SDA,OUT,UP,0);
    i2c_stop();
    if (!get_pin(PB,SDA)) {
        /* Release a slave left mid-byte across a warm reset. */
        for (unsigned i=0;i<9 && !get_pin(PB,SDA);++i) {
            i2c_pin(SCL,0); i2c_pin(SCL,1);
        }
        i2c_stop();
    }
    if (!get_pin(PB,SDA) || !get_pin(PB,SCL)) return;
    sensor = 0x1e;
    if (sensor_write(0x1b,0) && sensor_write(0x21,5) && sensor_write(0x1b,0xc0)) return;
    sensor = 0xc4;
    uint8_t id;
    if (!sensor_write(1,0x20) || !sensor_read(1,&id,1) || id != 0x13 ||
        !sensor_write(0xf,0) || !sensor_write(0x11,0x1e)) sensor = 0;
}

static bool moved;
static uint32_t axis_bits;
uint32_t hal_jitter(void) { return axis_bits ^ R32(0xe000e018u); } // SysTick VAL
bool hal_moved(void) { return moved; }
bool hal_right(void) {
    static bool right,valid;
    static unsigned retry,failures;
    static int16_t anchor[3];
    uint8_t b[6];
    moved=false;
    motion=(HalMotion){0};
    if (!sensor) {
        if (retry) { --retry; return right; }
        sensor_init();
        if (!sensor) { retry=3; return right; }
    }
    motion.address=sensor>>1;
    /* Match both OEM read sequences. Only the second part uses a burst. */
    bool ok=sensor==0x1e ?
        sensor_read(6,b,2) && sensor_read(8,b+2,2) && sensor_read(10,b+4,2) :
        sensor_read(2,b,6);
    if (!ok || (!(b[0]|b[1]|b[2]|b[3]|b[4]|b[5])) ||
        (b[0]&b[1]&b[2]&b[3]&b[4]&b[5])==255) {
        if (++failures>=3) { sensor=0;valid=false;failures=0; }
        return right;
    }
    failures=0;
    motion.valid=1;
    int16_t xyz[3];
    for (unsigned j=0;j<3;j++) {
        unsigned lo=b[2*j],hi=b[2*j+1];
        xyz[j]=sensor==0x1e ? ((int16_t)(lo+256*hi) >> 4) :
                               ((int16_t)(((lo&15)+16*hi)<<4) >> 4);
        motion.xyz[j]=xyz[j];
        axis_bits=(axis_bits<<2) | ((uint16_t)xyz[j]&3u);
        int delta=xyz[j]-anchor[j];
        if (valid && (delta>350 || delta< -350)) moved=true;
    }
    // Keep an anchor through jitter and gradual tilts, even in fixed orientation.
    if (!valid || moved) for (unsigned j=0;j<3;j++) anchor[j]=xyz[j];
    valid=true;
    // The second PCB uses the first axis (0x0801743e swaps destinations).
    int value=xyz[sensor==0x1e];
    if (value < -700) right=true;
    if (value > 700) right=false;
    return right;
}

bool hal_right_paced(void (*service)(void)){
    motion_service=service;
    bool right=hal_right();
    motion_service=NULL;
    return right;
}

/* SPI2: PB13 SCK, PB15 MOSI, PB14 /CS, PA8 D/C, PB12 /RESET. */
static uint32_t lcd_errors;
uint32_t hal_lcd_errors(void) { return lcd_errors; }

static bool lcd_result(bool success) {
    // Count each aborted command or pixel burst once, including a failed drain.
    if (!success && lcd_errors<UINT32_MAX) ++lcd_errors;
    return success;
}

static bool lcd_tx(unsigned v) {
    if (!wait_reg(&SPI2(8),2,2,2048)) return false;
    SPI2(12)=v;
    return true;
}
static bool lcd_end(void) {
    bool ok = wait_reg(&SPI2(8),0x82,2,2048);
    pin(PB,14,1);
    return ok;
}
static bool command(uint8_t op,const uint8_t *data,unsigned count) {
    pin(PA,8,0);
    pin(PB,14,0);
    bool ok = lcd_tx(op);
    ok = lcd_end() && ok;
    pin(PA,8,1);
    if (ok && count) {
        pin(PB,14,0);
        for (unsigned i=0;ok && i<count;++i) ok = lcd_tx(data[i]);
        ok = lcd_end() && ok;
    }
    return lcd_result(ok);
}

bool hal_lcd_sleep(void) {
    return command(0x28,NULL,0) && command(0x10,NULL,0);
}
bool hal_lcd_wake(void) { return command(0x11,NULL,0); }
bool hal_lcd_on(void) { return command(0x29,NULL,0); }

bool hal_rotate(bool right) {
    uint8_t v = right ? 0x70 : 0xa0;
    return command(0x36,&v,1);
}

bool hal_lcd(unsigned x,unsigned y,const uint16_t *rgb565,unsigned n) {
    if (!rgb565 || !n || x>=320 || y>=172) return false;
    if (n>320-x) n=320-x;
    unsigned end = x+n-1;
    const uint8_t col[4] = {x>>8,x,end>>8,end};
    const uint8_t row[4] = {0,y+34,0,y+34};
    if (!command(0x2a,col,4) || !command(0x2b,row,4) || !command(0x2c,NULL,0)) return false;
    SPI2(0)=0xcb47; // 16-bit pixel words, MSB first
    pin(PB,14,0);
    bool ok=true;
    for (unsigned i=0;ok && i<n;++i) ok=lcd_tx(rgb565[i]);
    ok=lcd_end() && ok;
    SPI2(0)=0xc347;
    return lcd_result(ok);
}

static void delay20(void) {
    // At least 20 ms at 144 MHz (SUBS + conditional branch).
    for (int i=0;i<20;++i) { spin(72000); hal_feed(); }
}
static bool display_init(void) {
    pin(PA,8,1); pin(PB,14,1); pin(PB,12,0);
    gpio(PA,8,OUT,UP,0);
    gpio(PB,12,OUT,UP,0);
    gpio(PB,14,OUT,UP,0);
    gpio(PB,13,AF,UP,5);
    gpio(PB,15,AF,UP,5);
    SPI2(0)=0xc347;
    delay20();
    pin(PB,12,1);
    delay20();
    if (!command(0x11,NULL,0)) return false;
    delay20();
    if (!command(0x11,NULL,0)) return false;
    delay20(); delay20();
    static const uint8_t init[]={
        0x36,1,0xa0, 0x3a,1,5, 0xb2,5,12,12,0,0x33,0x33, 0xb7,1,0x35,
        0xbb,1,0x32, 0xc2,1,1, 0xc3,1,0x23, 0xc4,1,0x20, 0xc6,1,1,
        0xd0,2,0xa4,0xa1,
        0xe0,14,0xd0,8,14,9,9,5,0x31,0x33,0x48,0x17,0x14,0x15,0x31,0x34,
        0xe1,14,0xd0,8,14,9,9,0x15,0x31,0x33,0x48,0x17,0x14,0x15,0x31,0x34,
        0x21,0, 0x29,0
    };
    for (unsigned i=0;i<sizeof init;i+=2+init[i+1]) {
        if (!command(init[i],init+i+2,init[i+1])) return false;
    }
    return true;
}

bool hal_init(void) {
    hal_feed();
    if (!clocks()) return false;
    gpio(PA,10,INPUT,UP,0);
    gpio(PA,15,INPUT,UP,0);
    gpio(PB,8,INPUT,UP,0);
    gpio(PB,9,INPUT,UP,0);
    gpio(PC,13,INPUT,UP,0);
    gpio(PF,0,INPUT,UP,0);
    gpio(PF,1,INPUT,UP,0);
    pin(PC,14,1); pin(PC,15,0);
    gpio(PC,14,OUT,UP,0);
    gpio(PC,15,OUT,UP,0);
    gpio(PA,0,ANALOG,FLOATING,0);
    gpio(PA,1,ANALOG,FLOATING,0);
    gpio(PA,2,ANALOG,FLOATING,0);
    gpio(PA,4,ANALOG,FLOATING,0);
    pin(PB,6,1);
    gpio(PB,6,OUT,UP,0);
    gpio(PB,5,AF,DOWN,6);
    gpio(PB,7,AF,DOWN,6);
    SPI3(0)=0xcb57; // APB1 /8 = 9 MHz, 16 bits, CPOL=CPHA=1
    hal_stop();
    pwm();
    if (!display_init()) return false;
    /* Cold start: let the accelerometer power up during LCD reset. */
    sensor_init();
    return true;
}

void hal_off(void) {
    hal_stop();
    hal_tone(0);
    hal_brightness(0);
    command(0x28,NULL,0);
    command(0x10,NULL,0);
    hal_power_hold(false);
    // USB may continue supplying the MCU. Require a *new* power press.
    while (!get_pin(PA,10)) hal_feed();
    do {
        while (get_pin(PA,10)) {
            hal_feed();
            if ((R32(0xe000e010u)&3)==3) __asm volatile("wfi");
        }
        delay20();
    } while (get_pin(PA,10));
    __asm volatile("dsb");
    R32(0xe000ed0cu) = 0x05fa0004u;
    for (;;) __asm volatile("nop");
}
