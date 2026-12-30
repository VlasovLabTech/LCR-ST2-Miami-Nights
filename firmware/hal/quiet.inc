// 1.10.0 T8. Timers stay phase locked. Output is held at lut[0] from
// the I/J1 boundary. PC14 (reference resistor) and regular U/I gains
// are untouched. PC15 selects the input of the separate U/I path.
// The whole slot uses CH0 x1 with PC15 low. Only the late window counts.
enum { QUIET_BEGIN=260, QUIET_LEN=40, QUIET_PRE=5, SLICE=50 };
_Static_assert(QUIET_BEGIN+QUIET_LEN==300 && 200%QUIET_LEN==0 &&
               (QUIET_LEN/2)%QUIET_PRE==0,"quiet window scaling");
static struct {
    _Alignas(4) uint16_t wave[800];
    uint16_t bank;
    uint8_t sample_block,slice;
    bool on;
} quiet;

static void sine_bank(uint16_t *dst,unsigned words,unsigned period){
    for(unsigned i=0;i<words;i+=period)
        memcpy(dst+i,lut,period*sizeof(*lut));
}
static void flat_bank(uint16_t *dst,unsigned words){
    uint16_t mid=lut[0];
    for(unsigned i=0;i<words;i++)dst[i]=mid;
}
static void quiet_start(const Rate *r){
    quiet.on=J1_LAB==2 && plan.side==LAB_LCR && guard_mv && plan.wave==M_SINE;
    quiet.slice=0;
    quiet.bank=plan.fi==4 ? 360 : 400;
    quiet.sample_block=plan.fi==4 ? 15 : plan.fi==3 ? 4 : 1;
    unsigned size=r->points;
    if(quiet.on){
        size=2u*quiet.bank;
        sine_bank(quiet.wave,size,r->points);
    }
    DMA(0x20)=size;
    DMA(0x28)=(uint32_t)(quiet.on ? quiet.wave : lut);
    __asm volatile("dmb" ::: "memory");
}

// Low frequencies: call every 50 decimated words (100 DAC ticks).
// The slow DAC ring spans exactly one ADC block. Change only portions
// that have finished playing, well ahead of their next read.
static void slow_schedule(unsigned part){
    if(channel==1 && remaining==1 && part==6)
        flat_bank(quiet.wave,400);            // prepare start of next slot
    if(channel!=2)return;
    if(part==2)flat_bank(quiet.wave+400,200); // hold through tick 599
    if(part==5)memcpy(quiet.wave,lut,800);    // restore next U, first cycle
    if(part==7)memcpy(quiet.wave+400,lut,400);
}
// High frequencies: update the idle half for the block AFTER the one
// now playing. One block of advance is needed even before entering J1.
static void fast_schedule(unsigned half,unsigned done){
    uint16_t *idle=quiet.wave+half*quiet.bank;
    if(channel==1 || done==0)flat_bank(idle,quiet.bank);
    else if(done==quiet.sample_block-1u || done==quiet.sample_block)
        sine_bank(idle,quiet.bank,rates[plan.fi].points);
    __asm volatile("dmb" ::: "memory");
}
