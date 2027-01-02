/* OTG FS register sequencing and HID EP0. Only the user at the instrument can enable CAL TX. */
#include "link.h"
#include "version.h"
#include "scope.h"
#include "hal/hal.h"
typedef uint8_t u8;
typedef uint32_t u32;
#define W(x) (*(volatile u32 *)(x))
static struct {
    u32 pins,setup[2],seen,ver,now,sof,last;
    u8 phase,pending,idle,delay,cal_tx,reads;
    u32 reader_at;
} usb;
static struct {
    u32 words[12];
    u8 active,received;
} scope_out;
static void scope_reset(void){
    remote_flush();
    scope_out.active=0;
    scope_cancel();
}
static Report published={.magic=0x42325453};
uint32_t crc32(const void *src,unsigned n){
    uint32_t crc=~0u;
    const uint8_t *p=src;
    while(n--){
        crc^=*p++;
        for(int j=0;j<8;++j)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);
    }
    return ~crc;
}
#define OTG(a) W(0x50000000u+(a))
#define CRM(a) W(0x40023800u+(a))
#define GPA(a) W(0x40020000u+(a))
#define BIT(n) (1u<<(n))
/* AT32F423 RM 21.5.4 and 22. The PLL uses HICK. Leave PLL, HICKDIV,
   CRM factory trim and CPU clock select alone. ACC temporarily trims the
   shared oscillator against USB SOF, only while this interface is on. */
#define ACCREG(a) W(0x40017400u+(a))
static void usb_clock_on(void){
    if(CRM(0xa0)&BIT(12))CRM(0xa0)|=BIT(13);
    CRM(0x44)|=BIT(29); (void)CRM(0x44);
    CRM(0x24)|=BIT(29);CRM(0x24)&=~BIT(29);
    ACCREG(0x0c)=7980;ACCREG(0x10)=8000;ACCREG(0x14)=8020;
    ACCREG(4)=0x102; ACCREG(4)=0x103;
}
static void usb_clock_off(void){
    ACCREG(4)=0x100;
    CRM(0xa0)&=~BIT(13);
    CRM(0x44)&=~BIT(29);
}
/* Reuse the attach countdown as a high-water mark after soft connect.
   Bit 7 latches ACC ready. A host reset must not erase the last clue. */
static void usb_step(unsigned n){
    if((usb.delay&15)<n)usb.delay=(usb.delay&128)|n;
}
#define SETUP_SIZE ((3u<<29)|BIT(19)|24u)
#define ARM_EP (BIT(31)|BIT(26))
#define EP1CFG (BIT(15)|(3u<<18)|BIT(22)|64u)
enum { USB_OFF,USB_INIT,USB_ATTACHED,USB_STREAM,USB_ERR };
/* Keep the 64-byte input and the original 8-byte heartbeat prefix. */
typedef struct {
    u8 prefix[8];
    u32 ms;
    MeterWindow window;
    HalMotion motion;
    u32 misses,recoveries;
} Diagnostics;
_Static_assert(sizeof(Diagnostics)==48,"feature layout");
static const u8 report_desc[]={
    0x06,0x63,0xff,0x09,2,0xa1,1,0x15,0,0x26,0xff,0,0x75,8,0x95,64,0x09,3,0x81,2,
    0x95,sizeof(Diagnostics),0x09,4,0xb1,2,0xc0
};
/* 1209:0001 is shared. In-house testing only. https://pid.codes/1209/0001/ */
static const u8 device_desc[]={
    18,1,0,2,0,0,0,64,ST2_VID&255,ST2_VID>>8,ST2_PID&255,ST2_PID>>8,
    ST2_BCD&255,ST2_BCD>>8,0,1,0,1  /* No manufacturer string. Product is string 1. */
};
static const u8 config_desc[]={
    9,2,34,0,1,1,0,0xc0,50,
    9,4,0,0,1,3,0,0,0,
    9,0x21,0x11,1,0,1,0x22,sizeof(report_desc),0,
    7,5,0x81,3,64,0,2
};
// UTF-16LE on this target. Replace the terminator with the two-byte header.
#define USB_TEXT(name, text) \
    static const struct { u8 bytes, type; uint16_t chars[sizeof(text)/2-1]; } \
        name={sizeof(text),3,text}; \
    _Static_assert(sizeof(name)==sizeof(text) && sizeof(name)<64,"EP0 string size")
USB_TEXT(product, u"LCR-ST2 Miami Nights");
static const u8 lang[]={4,3,9,4};
static void fields(volatile u32 *r,unsigned shift,u32 mask,u32 bits){
    *r=(*r & ~(mask<<shift))|((bits&mask)<<shift);
}
static void usb_stop(void){
    scope_reset();
    usb.cal_tx=0;
    if(usb.phase && usb.phase!=USB_ERR){
        OTG(0x804)|=2;
        OTG(0x38)=0;
        CRM(0x14)|=BIT(7);
        CRM(0x14)&=~BIT(7);
        CRM(0x34)&=~BIT(7);
        usb_clock_off();
        u32 old=usb.pins;
        fields(&GPA(0x24),12,255,old>>14);
        fields(&GPA(8),22,15,old>>6);
        fields(&GPA(12),22,15,old>>10);
        fields(&GPA(4),11,3,old>>4);
        fields(&GPA(0),22,15,old);
    }
    usb.phase=USB_OFF;
}
static void usb_fail(void){
    u8 local=usb.cal_tx;
    usb_stop();usb.phase=USB_ERR;
    usb.cal_tx=local;
}
static int usb_wait(u32 mask,u32 value){
    for(unsigned i=0;i<2048;i++)if((OTG(16)&mask)==value)return 1;
    return 0;
}
static void usb_start(void){
    /* Require the stock 144 MHz clock tree. PA9 is not VBUS here. */
    if(CRM(0x44)&BIT(29)){usb.phase=USB_ERR;return;}
    if((CRM(0x34)&BIT(7)) || !(CRM(0)&BIT(25)) || (CRM(4)&0x477fcfu)!=0x11201u ||
       (CRM(8)&12)!=8 || (CRM(0xa0)&BIT(13)) || (CRM(0xa4)&0xf000u)){
        usb.phase=USB_ERR;return;
    }
    usb.pins=((GPA(0)>>22)&15)|(((GPA(4)>>11)&3)<<4)|
        (((GPA(8)>>22)&15)<<6)|(((GPA(12)>>22)&15)<<10)|(((GPA(0x24)>>12)&255)<<14);
    fields(&GPA(0x24),12,255,0xaa);
    fields(&GPA(4),11,3,0);fields(&GPA(8),22,15,15);fields(&GPA(12),22,15,0);
    fields(&GPA(0),22,15,10);
    usb_clock_on();
    CRM(0x34)|=BIT(7); (void)CRM(0x34);
    CRM(0x14)|=BIT(7);CRM(0x14)&=~BIT(7);
    usb.phase=USB_INIT;
    usb.delay=16;usb.seen=0;usb.idle=0;usb.pending=0;
    OTG(8)=0;OTG(0x18)=0;
    if(!usb_wait(BIT(31),BIT(31))){usb_fail();return;}
    OTG(16)=1;
    if(!usb_wait(1,0)){usb_fail();return;}
    OTG(0x804)|=2;
    OTG(0x0c)=(OTG(0x0c)&~(BIT(29)|(15u<<10)))|BIT(30)|(5u<<10);
    OTG(0x38)=BIT(16)|BIT(21);
    OTG(0xe00)=0;
    /* Poll the event flags with the global interrupt gate kept closed. */
    OTG(0x18)=BIT(3)|BIT(4)|BIT(10)|BIT(11)|BIT(12)|BIT(13)|BIT(18)|BIT(19);
}
static int usb_flush(u32 cmd){
    OTG(0x10)=cmd;
    return usb_wait(BIT(4)|BIT(5),0);
}
static void usb_setup_arm(void){
    OTG(0xb10)=SETUP_SIZE;
    OTG(0xb00)=BIT(15)|ARM_EP;
}
static void usb_reset_bus(void){
    scope_reset();
    if(usb.cal_tx)usb.cal_tx=1;
    OTG(0x800)=3;
    OTG(0x24)=128;
    OTG(0x28)=(32u<<16)|128;
    OTG(0x104)=(32u<<16)|160;
    /* With polling, USBRST, ENUMDONE and the first SETUP can be pending
       at once. Do not discard an already queued request at bus reset. */
    if(!usb_flush(BIT(5)|(16u<<6))){usb_fail();return;}
    if(usb.phase==USB_INIT && !usb_flush(BIT(4))){usb_fail();return;}
    for(unsigned i=0;i<8;i++)OTG(0xb00+32*i)=BIT(27);
    OTG(0x908)=0xffff;OTG(0x928)=0xffff;
    OTG(0x920)=BIT(27);OTG(0x900)=BIT(27);
    OTG(0x810)=11;OTG(0x814)=11;OTG(0x81c)=0x10003;
    OTG(0xb10)=SETUP_SIZE;
    usb.phase=USB_ATTACHED;usb.pending=0;usb.idle=usb.reads=0;
}
static void usb_in(unsigned ep,const u8 *bytes,unsigned n){
    u32 a=0x900+0x20*ep;
    OTG(a+8)=0xffffffff;
    OTG(a+16)=BIT(19)|n;
    OTG(a)=(ep?EP1CFG:BIT(15))|ARM_EP;
    for(unsigned k=0;k<n;k+=4){
        u32 v=0;
        for(unsigned j=0;j<4 && k+j<n;j++)v|=(u32)bytes[k+j]<<(8*j);
        OTG(0x1000+0x1000*ep)=v;
    }
}
/* Two 242-word metrology tables. 19 reports each, last eight words
 * include the DC scale and service mask. No flash writes, RAM table
 * replacement or EP0 selection. RAM is compared locally, never sent. */
typedef struct {
    u32 tag;
    u8 round,slot,index,flags;
    u32 fields[13];
    u32 crc;
} CalReport;
_Static_assert(sizeof(CalReport)==64,"CAL layout");
#define LIVE_CAL ((const volatile u32 *)meter_table())
static const volatile u32 *coeffs(unsigned slot){
    return (const volatile u32 *)(slot?0x08006000u:0x08005800u);
}
__attribute__((noinline))
static void usb_cal(void){
    unsigned seq=usb.cal_tx;
    if(!seq || seq>228){usb.cal_tx=0;return;}
    unsigned k=seq-1, slot=(k/19)%2, index=k%19;
    const volatile u32 *table=coeffs(slot);
    CalReport p;
    p.tag=0x064c4143u; /* CAL 06 */
    p.round=k/38;p.slot=slot;p.index=index;p.flags=0;
    for(unsigned j=0;j<13;j++){
        unsigned word=index*13+j;
        u32 value=0;
        if(word<242){
            value=table[word];
            if(!LIVE_CAL || value!=LIVE_CAL[word])p.flags=1;
        }
        p.fields[j]=value;
    }
    p.crc=crc32(&p,60);
    usb_in(1,(const u8 *)&p,sizeof p);
    usb.cal_tx=seq==228?1:seq+1;
}
static void usb_report(unsigned ep,unsigned n){
    usb_in(ep,(const u8 *)&published,n<64?n:64);
}
static void usb_stall(void){
    OTG(0x900)|=BIT(21);
    OTG(0xb10)=SETUP_SIZE;
    OTG(0xb00)=BIT(15)|BIT(21)|ARM_EP;
}
/* Standard EP0 setup and class requests. A validated feature report
 * controls captures. All descriptor responses fit one EP0 transfer. */
__attribute__((noinline))
static void usb_control(u32 a,u32 b){
    Diagnostics diag;
    unsigned k=a&65535u,v=a>>16,index=b&65535u,limit=b>>16;
    unsigned n=0;
    u8 val[2]={0,0};
    const u8 *ptr=val;
    if(k==0x0921 && !index && v==0x300 && limit==sizeof scope_out.words &&
       usb.phase==USB_STREAM && !usb.cal_tx){
        scope_out.active=1;
        scope_out.received=0;
        OTG(0xb10)=(3u<<29)|BIT(19)|64u;
        OTG(0xb00)=BIT(15)|ARM_EP;
        return;
    }
    if(!(a&0x80) && limit){usb_stall();return;}
    if(k==0x0680 && v==0x100){ptr=device_desc;n=sizeof(device_desc);}
    else if(k==0x0680 && v==0x200){ptr=config_desc;n=sizeof(config_desc);}
    else if(k==0x0680 && v==0x300){ptr=lang;n=sizeof(lang);}
    else if(k==0x0680 && v==0x301){ptr=(const u8 *)&product;n=sizeof(product);}
    else if(k==0x0681 && v==0x2100 && !index){ptr=config_desc+18;n=9;}
    else if(k==0x0681 && v==0x2200 && !index){ptr=report_desc;n=sizeof(report_desc);}
    else if(k==0x0500 && v<=127 && !index){
        fields(&OTG(0x800),4,127,v);
    }else if(k==0x0900 && v<=1 && !index){
        if(!usb_flush(BIT(5)|(1u<<6))){usb_fail();return;}
        OTG(0x928)=0xffffffff;
        OTG(0x920)=v?(EP1CFG|BIT(28)|BIT(27)):BIT(27);
        scope_reset();
        usb.phase=v?USB_STREAM:USB_ATTACHED;usb.reads=0;
        usb.seen=usb.ver-2;
    }else if(k==0x0880){val[0]=usb.phase==USB_STREAM;n=1;}
    else if(k==0x0080||k==0x0081||k==0x0082){
        if(k==0x0080)val[0]=1;
        if(k==0x0082 && index==0x81)val[0]=(OTG(0x920)>>21)&1;
        n=2;
    }else if(k==0x0102 && index==0x81 && !v){
        OTG(0x920)=EP1CFG|BIT(28)|BIT(27);
    }else if(k==0x0302 && index==0x81 && !v){OTG(0x920)|=BIT(21);}
    else if(k==0x0a81 && !index){n=1;}
    else if(k==0x0b01 && !v && !index){ /* only alternate 0 */ }
    else if(k==0x0a21 && !index && !(v&255)){usb.idle=v>>8;}
    else if(k==0x02a1 && !index && !v){val[0]=usb.idle;n=1;}
    else if(k==0x01a1 && !index && v==0x300 && limit>=8 && usb.phase==USB_STREAM){
        diag=(Diagnostics){{'S','T','2','B','L','O','G',1},usb.now,
            meter_window(),hal_motion(),hal_misses(),meter_recoveries()};
        // Byte 31 keeps U/I clipping in bits 0..1. Bit 7 advertises the
        // LCD counter in bits 2..6. Older receivers ignore all six bits.
        u32 errors=hal_lcd_errors();
        diag.window.clip|=0x80 | ((errors<31 ? errors : 31)<<2);
        u32 dt=usb.now-usb.reader_at;
        if(!usb.reads || dt>=3000)usb.reads=1;
        else if(dt>=250)usb.reads=2;
        usb.reader_at=usb.now;
        ptr=(const u8 *)&diag;n=sizeof diag;
    }else if(k==0x01a1 && !index && v==0x100 && limit){
        usb_report(0,limit);usb_setup_arm();return;
    }else {usb_stall();return;}
    if(n>limit)n=limit;
    usb_in(0,ptr,n);
    if(ptr==device_desc)usb_step(4);
    if(k==0x0500)usb_step(6);
    if(ptr==config_desc)usb_step(7);
    usb_setup_arm();
}
__attribute__((noinline))
static void usb_poll(void){
    if(usb.phase==USB_ERR || !usb.phase)return;
    if(usb.phase==USB_INIT){
        if(--usb.delay)return;
        OTG(0x14)=0xffffffff;
        usb_reset_bus();
        if(usb.phase!=USB_ERR)OTG(0x804)&=~2u;
        return;
    }
    u32 g=OTG(0x14);
    if(g&BIT(3))usb.sof=usb.now;
    if(ACCREG(0)&1)usb.delay|=128;
    if(g&(BIT(3)|BIT(10)|BIT(11)))OTG(0x14)=g&(BIT(3)|BIT(10)|BIT(11));
    if(OTG(0x908)&1){
        if((usb.delay&15)==4)usb_step(5);
        OTG(0x908)=1;
    }
    if(g&BIT(12)){
        usb_step(1);
        OTG(0x14)=BIT(12);
        usb_reset_bus();
        if(usb.phase==USB_ERR)return;
    }
    if(g&BIT(13)){
        OTG(0x14)=BIT(13);
        (void)OTG(0x808);
        usb_step(2);
        OTG(0x0c)=(OTG(0x0c)&~(15u<<10))|(5u<<10);
        OTG(0xb00)=BIT(15);
        OTG(0x900)=BIT(15);
        OTG(0x804)|=BIT(8);
    }
    for(unsigned z=0;z<8 && (OTG(0x14)&BIT(4));z++){
        u32 s=OTG(0x20),count=(s>>4)&2047,type=(s>>17)&15;
        if(type==6 && count==8 && !(s&15)){
            usb_step(3);
            scope_out.active=0;
            usb.setup[0]=OTG(0x1000);
            usb.setup[1]=OTG(0x1000);
            usb.pending=1;
        }else if(type==4 && !(s&15) && usb.pending==1){
            usb.pending=3; /* SETUP stage done status popped */
        }else if(type==2 && !(s&15) && scope_out.active && count==sizeof scope_out.words){
            for(unsigned j=0;j<12;j++)scope_out.words[j]=OTG(0x1000);
            scope_out.received=1;
        }else if(type==2||type==6){
            if(count>64){usb_fail();return;}
            for(unsigned j=0;j<count;j+=4)(void)OTG(0x1000);
        }
    }
    u32 out=OTG(0xb08);
    if(out)OTG(0xb08)=out;
    if(out&8)usb.pending|=2;
    if(usb.pending==3){
        usb.pending=0;
        usb_control(usb.setup[0],usb.setup[1]);
    }else if((out&1) && !usb.pending){
        if(scope_out.active){
            scope_out.active=0;
            if(scope_out.received && !usb.cal_tx &&
               (scope_request(scope_out.words,usb.now) || remote_request(scope_out.words,usb.now))){
                usb_in(0,NULL,0); // status stage
                usb_setup_arm();
            }else usb_stall();
        }else usb_setup_arm();
    }
    if(usb.phase!=USB_STREAM)return;
    OTG(0x928)=1; /* W1C transfer complete. EPENA and FIFO space gate writes. */
    if(usb.cal_tx){
        if(!(OTG(0x920)&(BIT(31)|BIT(21))) && (OTG(0x938)&65535u)>=16)usb_cal();
        return;
    }
    if(!(OTG(0x920)&(BIT(31)|BIT(21))) &&
       (OTG(0x938)&65535u)>=16){
        u32 words[16];
        if(remote_reply(words))usb_in(1,(const u8 *)words,64);
        else if(usb.seen!=usb.ver){
            usb.seen=usb.ver;
            usb_report(1,64);
        }else{
            if(scope_packet(words,usb.now))usb_in(1,(const u8 *)words,64);
        }
    }
}
#undef ARM_EP
#undef EP1CFG
#undef SETUP_SIZE
#undef OTG
#undef GPA
#undef CRM
#undef BIT
#undef ACCREG

void link_publish(const Report *p){
    published=*p;
    published.magic=0x42325453; // ST2B
    usb.ver+=2;
}
void link_set(bool enabled,bool export_cal,uint32_t now){
    if(!enabled){
        if(usb.phase)usb_stop();
        return;
    }
    if(!usb.phase || (usb.phase==USB_ERR && now-usb.last>2000)){
        usb.last=now;
        usb_start();
    }
    if(!export_cal)usb.cal_tx=0;
    else if(!usb.cal_tx){scope_reset();usb.cal_tx=1;}
}
void link_poll(uint32_t now){
    usb.now=now;
    if(usb.phase==USB_INIT){
        if(now==usb.last)return;
        usb.last=now;
    }
    usb_poll();
}
bool link_host(void){
    return usb.phase==USB_STREAM && usb.now-usb.sof<200;
}
bool link_fresh_sof(uint32_t now){
    // Much shorter than the UI host timeout. Never extends a stopped link.
    return usb.phase==USB_STREAM && now-usb.sof<3u;
}
bool link_recording(void){
    return link_host() && usb.reads==2 && usb.now-usb.reader_at<3000;
}
