/* Dedicated passive CH0 capture. Same timer trigger and ADC DMA mapping
 * as the existing LCR sampler, but no DAC, TMR2, mux switching or DMA IRQ.
 * The only IRQ writer of the LCR overlay is disabled by hal_stop(). */
static uint16_t wave_position;
bool hal_wave_start(unsigned step,unsigned g,uint16_t *ref16){
    if(guard_latch || !ref16 || !good_gain(g,32) || step<36 || step>720000)return false;
    unsigned div=step>65536 ? 144 : 1;
    if(step%div)return false;
    hal_stop();
    if(guard_latch)return false;
    if(!pga(0x2a00u+(__builtin_ctz(g)<<4)) || !adc_on(false) ||
       !sense_reference(ref16)){
        hal_stop();
        ++dropped;
        return false;
    }
    // PA2 preempted conversions used the longest sample time. PA1 is
    // regular channel 1, same fast acquisition time as the 4 MS/s profile.
    ADC(0)=0;
    TMR1(0x28)=div-1;
    TMR1(0x2c)=step/div-1;
    TMR1(0x14)=1;
    TMR1(4)=0x20;
    DMA(0x100)=1;
    DMA(0x104)=5;
    DMA(0x0c)=WAVE_RING;
    DMA(0x10)=0x4001204c;
    DMA(0x14)=(uintptr_t)workspace.scan.dma;
    DMA(4)=0xff;
    DMA(8)=0x25a1; // circular halfwords, memory increment, no IRQ
    ADC(8)=0x10000301;
    wave_wrapped=false;
    wave_position=UINT16_MAX;
    run_state=WAVE;
    __asm volatile("dmb" ::: "memory");
    TMR1(0)=1;
    return true;
}

uint16_t *hal_wave_held(void){return workspace.scan.held;}

/* Return up to two periods of the display timebase, not signal periods.
 * -1: ADC stopped, DMA error, or overrun. 0: collecting / retry.
 * Guard against producer wrap even if the foreground stalled for a full
 * revolution. Copy to scratch first, never into the displayed frame. */
static int wave_copy(const uint16_t **data){
    if(run_state!=WAVE || (DMA(0)&8) || (ADC(0)&32))return -1;
    if(DMA(0)&2){
        wave_wrapped=true;
        wave_position=UINT16_MAX;
        DMA(4)=2;
    }
    __asm volatile("dmb" ::: "memory");
    unsigned left=DMA(0x0c);
    if(!left || left>WAVE_RING)return -2;
    if(left==wave_position)return 0; // no new data or full turn since last read
    unsigned end=WAVE_RING-left;
    // Ignore the first four conversion results after reprogramming the path.
    if(!wave_wrapped && end<WAVE_N+4)return 0;
    unsigned n=wave_wrapped || end>=2*WAVE_N+4 ? 2*WAVE_N : end-4;
    unsigned first=(end+WAVE_RING-n)%WAVE_RING;
    uint16_t *p=workspace.scan.copy;
    const volatile uint16_t *buf=workspace.scan.dma;
    unsigned chunk=WAVE_RING-first;
    if(chunk>n)chunk=n;
    // Aligned halfword reads, even when the ring splits on an odd index.
    for(unsigned i=0;i<chunk;i++)p[i]=buf[first+i];
    for(unsigned i=chunk;i<n;i++)p[i]=buf[i-chunk];
    __asm volatile("dmb" ::: "memory");
    unsigned after=DMA(0x0c),flags=DMA(0);
    if((flags&8) || (ADC(0)&32))return -1;
    if((flags&2) || !after || after>left || left-after>=WAVE_RING-n)return -2;
    wave_position=left;
    *data=p;
    return (int)n;
}
int hal_wave_read(const uint16_t **data){
    // A circular reload during the copy may recur at the same phase on
    // every UI tick. Try once immediately from the new write pointer.
    int n=wave_copy(data);
    if(n==-2)n=wave_copy(data);
    return n==-2 ? 0 : n;
}
