/* Miami Nights • 320 × 172 RGB565. One immutable UiView per refresh.
 * Called from the foreground. No heap, no framebuffer, no interrupts here. */
#include "ui.h"
#include <string.h>
#include "mn_face_D.h"
#include "mn_raster.h"
#include "splash/turbo_palms.h"
#include "splash/miami_off.h"
#include "splash/scanline30.h"

#include "../version.h"
#ifndef UI_VERSION
#define UI_VERSION ST2_RELEASE
#endif

enum { W=320, H=172 };
enum { STRIPE_RED=6, STRIPE_ORANGE=8, STRIPE_YELLOW=9,
       LOW_RED=16, DIM_DARK, DIM_MID, DIM_LIGHT, INK_COUNT };
_Static_assert(sizeof mn_palette/sizeof *mn_palette == INK_COUNT, "Missing status inks");
enum { LEFT, CENTER, RIGHT };
static uint8_t row[W];
static uint16_t transfer[W];
static uint8_t scene[W];
static UiView prev;
static unsigned valid;
static int y;

/* Hard-edged procedural shapes. All rectangles are half-open. */
static void rect(int x, int top, int w, int h, int k)
{
    if ((unsigned)(y-top) >= (unsigned)h) return;
    if (x<0) { w+=x; x=0; }
    if (x+w>W) w=W-x;
    if (w>0) memset(row+x,k,(size_t)w);
}
static void box(int x,int top,int w,int h,int k,int bevel)
{
    int a=y-top, b=h-1-a;
    if (a<0 || b<0) return;
    int inset=bevel-(a<b?a:b);
    if (inset<0) inset=0;
    rect(x+inset,top,w-2*inset,h,k);
}
static void slash(int x,int top,int w,int h,int k,int tilt)
{
    rect(x-(y-top)*tilt/h,top,w,h,k);
}
static void select_row(int x,int top,int w,int h)
{
    if ((unsigned)(y-top)>=(unsigned)h) return;
    slash(x+8,top,w,h,y>=top+h-2?8:9,9);
    for (int i=0;i<4;i++) rect(x+13+i*2,top+(h-14)/2+2*i,2,14-4*i,0);
}
static void line(int x,int a,int end,int b,int k,int size)
{
    int sx=x<end?1:-1, sy=a<b?1:-1;
    int dx=(end-x)*sx, dy=(a-b)*sy, error=dx+dy;
    if (y<(sy>0?a:b) || y>=(sy>0?b:a)+size) return;
    for (;;) {
        rect(x,a,size,size,k);
        if (x==end && a==b) break;
        int e=2*error;
        if (e>=dy) { error+=dy; x+=sx; }
        if (e<=dx) { error+=dx; a+=sy; }
    }
}

/* The alphabet fits one byte per glyph index. Cache the offset of every
 * possible ASCII glyph, including '?', once, independent of string lifetimes. */
static uint8_t ascii[128];
static void prepare_font(void)
{
    if (ascii['A']) return;
    memset(ascii,(int)(mn_lookup('?')-mn_small)/7,sizeof ascii);
    for (unsigned i=0;i<sizeof mn_codepoint/sizeof *mn_codepoint;i++)
        if (mn_codepoint[i]<128) ascii[mn_codepoint[i]]=(uint8_t)i;
}
static unsigned codepoint(const char **s)
{
    unsigned c=(uint8_t)*(*s)++;
    if (c<128) return c;
    if (c>=192 && c<224 && ((uint8_t)**s&192)==128)
        return ((c&31)<<6) | ((uint8_t)*(*s)++&63);
    while (((uint8_t)**s&192)==128) (*s)++;
    return '?';
}
static int advance(unsigned ch,int zoom)
{
    return zoom ? 6*zoom : (ch==' ' || ch=='.' ? 7 : 13);
}
static int width(const char *s,int zoom)
{
    int w=0;
    while (*s) w+=advance(codepoint(&s),zoom);
    return w ? w-(zoom?zoom:2) : 0;
}
/* zoom=0 means the fixed height 17 px, including the narrower decimal. */
static void text(const char *s,int x,int top,int ink,int zoom,int bold,int anchor)
{
    int j=y-top;
    if ((unsigned)j>=(unsigned)(zoom?7*zoom:17)) return;
    if (anchor) x-=width(s,zoom)/(anchor==CENTER?2:1);
    while (*s && x<W) {
        unsigned ch=codepoint(&s);
        const uint8_t *g=ch<128 ? mn_small+7*ascii[ch] : mn_lookup(ch);
        if (!zoom) {
            if (x>=0 && x+(ch=='.'?5:11)<=W)
                mn_small_line(row+x,g,(unsigned)j,ch=='.',(uint8_t)ink);
        } else {
            unsigned bits=g[j/zoom];
            for (int i=0;i<5;i++)
                if (bits&(16u>>i)) rect(x+i*zoom,y,zoom+bold,1,ink);
        }
        x+=advance(ch,zoom);
    }
}
static void readout(const char *s,int x,int top,int k,int anchor)
{
    text(s,x,top,k,0,0,anchor);
}
static void center(const char *s,int x,int top,int k,int z,int bold)
{
    text(s,x,top,k,z,bold,CENTER);
}
static char *decimal(char *dst,uint32_t n)
{
    char buf[10];
    unsigned i=0;
    do { buf[i++]=(char)('0'+n%10); n/=10; } while(n);
    do { *dst++=buf[--i]; } while(i);
    *dst=0;
    return dst;
}
static void gauge(const UiView *v,int x)
{
    // Keep host and supply in separate slots, clear of the level selector.
    int supply=v->charging || v->external;
    if(v->usb && supply)x=288;
    int outline=v->battery<=25?LOW_RED:5;
    rect(x,8,26,14,outline); rect(x+2,10,22,10,1); rect(x+26,12,2,6,outline);
    int bars=v->battery<=100?(v->battery+24)/25:0;
    for (int i=0;i<bars;i++) rect(x+4+i*5,12,4,6,bars==1?LOW_RED:15);
    if (v->battery>100) rect(x+8,14,10,2,5);
    if (v->usb) {
        /* Fork, arrow and terminals. Fits the gap beyond the level selector. */
        int u=x-(supply?23:12);
        rect(u,8,2,15,14); rect(u-1,21,4,3,14);
        rect(u-1,7,4,2,14); rect(u,5,2,2,14);
        line(u,18,u-5,14,14,2); line(u,15,u+4,12,14,2);
        rect(u-6,12,4,3,14); rect(u+3,10,4,3,14);
    }
    int u=x-(v->usb && !v->charging ? 8 : v->usb ? 9 : 12);
    if (v->charging) {
        slash(u,5,6,9,9,6);
        rect(u-5,13,11,3,9);
        slash(u,16,5,9,9,7);
    } else if (v->external) {
        rect(u-4,6,2,6,9); rect(u+2,6,2,6,9);
        rect(u-6,11,12,3,9); box(u-5,13,10,7,9,2);
        rect(u-1,19,2,5,9);
    }
}
static void top_band(void)
{
    memset(row,y==29?3:1,W);
}
static void head(const UiView *v,const char *label,const char *tag)
{
    top_band();
    slash(12,6,5,17,STRIPE_RED,7); slash(19,6,5,17,8,7); slash(26,6,5,17,9,7);
    text(label,39,8,10,2,1,LEFT);
    if (tag) readout(tag,308,6,14,RIGHT);
    else gauge(v,280);
}
static int current_badge(const UiView *v)
{
    return v->page==UI_DIODE && v->if_alert && !v->held;
}
static void hold_badge(const UiView *v,int x,int top)
{
    int warn=(v->dc_warn&1) || current_badge(v);
    if ((!v->held && !warn) || (unsigned)(y-top)>=25) return;
    // Same four-pixel corners for the two states, within the HOLD dirty band.
    static const uint8_t corner[]={4,2,1,1};
    int j=y-top;
    if(j>12)j=24-j;
    int d=j<4 ? corner[j] : 0;
    rect(x-13+d,top,26-2*d,25,(v->dc_warn&1)?STRIPE_RED:STRIPE_YELLOW);
    if (warn) {
        rect(x-2,top+4,4,10,0);
        rect(x-2,top+17,4,4,0);
        return;
    }
    readout("H",x-6,top+4,0,LEFT);
}
// The voltage tools use the same selected-field convention as the LCR header.
// Keep everything to the left of the USB/plug/battery group.
static void volt_field(const char *s,int x,int w,int active,int normal){
    if(active)slash(x+6,0,w,29,9,10);
    text(s,x+w/2,8,active?0:normal,2,1,CENTER);
}
static void voltage_band(const UiView *v,const char *label){
    top_band();
    int active=!v->held && v->focus==0;
    slash(-4,0,85,29,active?9:2,10);
    slash(84,0,5,29,8,10);
    slash(91,0,4,29,6,10);
    center(label,36,8,active?0:10,2,1);
    gauge(v,283);
}
static void header(const UiView *v)
{
    static const char *const freq[]={"100 Hz","120 Hz","1 kHz","10 kHz","100 kHz"};
    static const char *const level[]={"1 V","0.6 V","0.3 V","0.1 V"};
    if(v->page==UI_VOLT){
        static const char *const speeds[]={"SYS","FAST","ADAPT","PREC"};
        voltage_band(v,"VOLT");
        volt_field(v->freq?"RAW":"LPF",101,61,v->focus==1,10);
        volt_field(v->freq?"--":speeds[v->level&3],172,78,v->focus==2,14);
        return;
    }
    int f=v->focus, large=v->mode[0] && !v->mode[1];
    top_band();
    slash(-5,0,75,30,f?2:9,12); slash(73,0,6,30,8,12); slash(82,0,5,30,STRIPE_RED,12);
    center(v->mode,32,large?5:8,f?10:0,large?3:2,1);
    {
        int sweep=v->page==UI_SWEEP, x=sweep?155:222;
        if (f==1) slash(93,0,95,30,9,10);
        if (f==2) slash(x-30,0,67,30,9,10);
        if (!sweep) readout(v->freq<5?freq[v->freq]:"--",135,6,f==1?0:v->hyb?STRIPE_ORANGE:10,CENTER);
        readout(v->level<4?level[v->level]:"--",x,6,f==2?0:v->hyb?STRIPE_ORANGE:14,CENTER);
        if (sweep) hold_badge(v,243,2);
    }
    gauge(v,283);
}

/* Never truncate a reading. The producer selects SI prefix and precision.
 * Try removing optional spaces, then use a second line for a long field. */
static const char *compact(char out[24],const char *s,int limit)
{
    if (width(s,0)<=limit) return s;
    char *d=out;
    while (*s && d<out+23) { if (*s!=' ') *d++=*s; s++; }
    *d=0;
    return out;
}
static void footer(const UiView *v)
{
    memset(row,y<132?3:1,W);
    if (v->page==UI_DIODE) {
        if (v->part=='R') {
            memset(row,0,W);
            return;
        }
        readout(v->label[0],6,143,14,LEFT);
        readout(v->field[0],38,143,v->if_alert?STRIPE_ORANGE:
                !strcmp(v->field[0],"WAIT")?STRIPE_YELLOW:10,LEFT);
        if (!strcmp(v->status,"EST") && v->field[1][0])
            readout(v->field[1],315,143,STRIPE_YELLOW,RIGHT);
        else if (v->vr[0] && v->field[1][0]) {
            /* Fixed right edges leave 15 px at 999 mV, 2 px at 1000 mV. */
            readout(v->label[1],130,143,9,LEFT);
            readout(v->field[1],237,143,10,RIGHT);
            readout(v->vr,315,143,14,RIGHT);
        }
        return;
    }
    slash(160,139,3,24,3,8);
    for (int i=0;i<2;i++) {
        int x=i?171:10, edge=i?311:144, w=edge-x;
        const char *lab=v->label[i];
        char tmp[24];
        int free=w-width(lab,0)-3;
        const char *val=compact(tmp,v->field[i],free);
        int multi=width(val,0)>free;
        int tol=i && v->page==UI_SORT && v->focus==3;
        if (tol) slash(x+1,136,46,30,9,7);
        int warning=i && (v->dc_warn&1);
        readout(lab,x,multi?133:143,warning?STRIPE_RED:tol?0:i?9:14,LEFT);
        readout(width(val,0)>w?"--":val,edge,multi?153:143,warning?STRIPE_RED:10,RIGHT);
    }
}


/* 8 × 11 secondary face for brightness and sorting. */
static const uint8_t mini[11][11]={
    {0x3c,0x66,0xc3,0xc3,0xc3,0xc3,0xc3,0xc3,0xc3,0x66,0x3c},
    {0x0c,0x1c,0x3c,0x6c,0x0c,0x0c,0x0c,0x0c,0x0c,0x3f,0x3f},
    {0x7e,0xc3,0xc3,0x03,0x03,0x0e,0x38,0x70,0xc0,0xff,0xff},
    {0x7e,0xc3,0xc3,0x03,0x06,0x3c,0x06,0x03,0xc3,0xc3,0x7e},
    {0x06,0x0e,0x1e,0x36,0x66,0xc6,0xc6,0xff,0xff,0x06,0x06},
    {0xff,0xff,0xc0,0xc0,0xfc,0xfe,0x07,0x03,0xc3,0xc6,0x7c},
    {0x3e,0x60,0xc0,0xc0,0xdc,0xe6,0xc3,0xc3,0xc3,0x66,0x3c},
    {0xff,0xff,0x03,0x06,0x06,0x0c,0x0c,0x18,0x18,0x30,0x30},
    {0x3c,0x66,0xc3,0xc3,0x66,0x3c,0x66,0xc3,0xc3,0x66,0x3c},
    {0x3c,0x66,0xc3,0xc3,0xc3,0x67,0x3b,0x03,0x03,0x06,0x7c},
    {0,0,0,0,0,0,0,0,0,0xc0,0xc0}
};
static int numeric_width(const char *s)
{
    int w=-1;
    while (*s) w+=*s++=='.'?4:9;
    return w;
}
static void digits(const char *s,int x,int top,int u,int v)
{
    if ((unsigned)(y-top)>=(unsigned)(11*v+3)) return;
    for (;*s;s++) {
        unsigned d=*s=='.'?10:(unsigned)(*s-'0');
        if (d>=11) return;
        for (int pass=0;pass<2;pass++) {
            int r=y-top-(pass?0:v*7/10);
            if ((unsigned)r>=(unsigned)(11*v)) continue;
            int j=r/v;
            unsigned bits=mini[d][j], above=j?mini[d][j-1]:0;
            for (int i=0;i<8;i++) {
                unsigned bit=128u>>i;
                if (bits&bit)
                    rect(x+i*u,y,u,1,!pass?3:(r%v<2 && !(above&bit)?11:10));
            }
        }
        x+=u*(d==10?4:9);
    }
}

/* 36 x 34 indices, low nibble first. Direct reads from Flash at either scale. */
static void picture(char part,int compact_tile,int offset)
{
    if ((unsigned)(y-46)>=68) return;
    const uint8_t *tile=part=='R'?mn_tile_r:part=='C'?mn_tile_c:part=='L'?mn_tile_l:NULL;
    if (!tile) return;
    if (compact_tile) {
        if ((unsigned)(y-63)>=34) return;
        const uint8_t *src=tile+18*(y-63);
        for (int i=0;i<18;i++) {
            int x=offset+5+2*i;
            row[x]=src[i]&15;
            row[x+1]=src[i]>>4;
        }
        return;
    }
    const uint8_t *src=tile+18*((y-46)/2);
    for (int i=0;i<18;i++) {
        int x=offset+(part=='L'?1:3)+4*i;
        row[x]=row[x+1]=src[i]&15;
        row[x+2]=row[x+3]=src[i]>>4;
    }
}
/* F2 Black Epoxy. Mirror the leads and body with the tips. Each cathode
 * position has its own highlights, so select its rows before mirroring. */
static void diode_icon(int mirror,int cathode_top,int show_signs)
{
    // Unknown polarity: keep the stripe, but mute the entire F2 including leads.
    static const uint8_t idle[16]={
        0,1,DIM_DARK,DIM_MID,DIM_MID,DIM_LIGHT,DIM_MID,DIM_LIGHT,
        DIM_MID,DIM_LIGHT,DIM_LIGHT,DIM_LIGHT,DIM_DARK,DIM_MID,DIM_LIGHT,DIM_LIGHT
    };
    if ((unsigned)(y-46)<68) {
        int line=34*cathode_top+(y-46)/2;
        const uint8_t *src=mn_diode_rows+11*mn_diode_index[line];
        for (int i=0;i<11;i++) {
            int x=mirror?W-16-4*i:12+4*i;
            int a=src[i]&15,b=src[i]>>4;
            if (!show_signs) { a=idle[a]; b=idle[b]; }
            row[x]=row[x+1]=mirror?b:a;
            row[x+2]=row[x+3]=mirror?a:b;
        }
    }
    if (!show_signs) return;
    int bottom=y>=105;
    int cy=bottom?112:47;
    if ((unsigned)(y-cy+7)>=14) return;
    int plus=bottom==cathode_top;
    int ink=plus?9:14;
    rect(mirror?W-5:0,cy-2,5,4,ink);
    rect(mirror?W-22:8,cy-2,14,4,ink);
    if (plus) rect(mirror?W-17:13,cy-7,4,14,ink);
}
static void voltage_icon(const UiView *v)
{
    int mirror=v->right, inv=!!v->reversed!=!!mirror, x=mirror?280:38;
    int top=inv?14:9,bot=inv?9:14;
    for (int i=0;i<2;i++) {
        int a=i?112:47, ink=i?bot:top;
        rect(mirror?x+13:0,a-1,mirror?27:x-12,3,ink);
        rect(mirror?315:0,a-3,5,7,ink);
        rect(x-8,a-2,16,4,ink);
        if (i==inv) rect(x-2,a-8,4,16,ink);
    }
    box(x-13,62,27,36,5,2); box(x-10,65,21,30,0,1);
    rect(x-6,inv?98:59,13,3,5);
    for (int i=0;i<3;i++) rect(x-7,70+8*i,15,5,i==1?15:i?bot:top);
}
typedef struct {
    uint8_t glyph[12], count, sign;
    int x, u, end, unit_x, badge;
} Number;
static Number number(const UiView *v)
{
    Number n={0};
    const char *s=v->value;
    if (!v->unit[0] || !s[0]) return n;
    if (*s=='-' || *s=='+') n.sign=(uint8_t)*s++;
    int sign=n.sign?26:0;
    int cells=numeric_width(s);
    int uw=width(v->unit,3);
    int lcr=v->page==UI_LCR;
    int end=lcr?(uw==15?282:uw<=33?270:W-uw-14):0;
    int limit=lcr?end-(sign?44:75):250-uw;
    int u=strlen(s)>=5?5:6;
    if (cells*u+sign>limit) u=5;
    if (cells*u+sign>limit || cells<=0 || uw>62) return n;
    int w=cells*u+sign;
    if (!lcr) {
        /* Reserve room for the wider R sprite even with 999.9 mΩ. */
        int center=v->part=='R'?197:190;
        end=(v->right?W-center:center)+((w-uw-10)>>1);
    }
    // Keep a gap beside the 72 px component. Move crowded values into
    // the space before the suffix, leaving the HOLD badge aligned with it.
    int shift=lcr && !sign && end-w<83 ? 83-(end-w) : 0;
    if(shift>5)shift=5;
    n.unit_x=end+9+(shift && end+9+uw<W-5);
    end+=shift;
    n.x=end-w+sign;
    n.u=u; n.end=end;
    n.badge=n.unit_x+uw/2;
    for (;*s;s++) {
        if (*s!='.' && (*s<'0' || *s>'9')) return (Number){0};
        n.glyph[n.count++]=*s=='.'?10:(uint8_t)(*s-'0');
    }
    return n;
}
static void meter_status(const UiView *v)
{
    if (v->page==UI_LCR) {
        int z=width(v->status,2)<=72?2:1;
        center(v->status,37,z==2?115:119,!strcmp(v->status,"WEAK")?9:5,z,1);
    } else if (y>=121 && y<=128) {
        /* Reserve a blank row between the bottom cross, status and footer. */
        int x=v->right?280:39;
        if (v->page==UI_DIODE && !strcmp(v->status,"EST") && v->field[1][0])return;
        if (width(v->status,2)<=72)
            center(v->status,x,121-(y-121)*6/8,
                   v->page==UI_DIODE && !strcmp(v->status,"EST")?STRIPE_YELLOW:5,2,0);
        else center(v->status,x,121,5,1,1);
    }
}
static void reading(const UiView *v,const Number *n,int x0,int x1)
{
    int lcr=v->page==UI_LCR;
    if (v->part && (lcr || v->page==UI_DIODE)) {
        int offset=!lcr && v->right?W-78:0;
        if (x0<offset+76 && x1>offset)
            picture(v->part,n->sign && n->x<101,offset);
    } else if (v->page==UI_DIODE && (v->right?x1>W-56:x0<56)) {
        /* Empty tips have no measured side. Suppress both marks. */
        if (!v->unit[0]) diode_icon(v->right,0,0);
        else if (n->count && (v->unit[0]=='V' || (v->unit[0]=='m' && v->unit[1]=='V')))
            diode_icon(v->right,!!v->reversed!=!!v->right,1);
    }
    if (n->count) {
        if (v->page==UI_VOLT) voltage_icon(v);
        if (n->sign) {
            rect(n->x-25,74,20,7,9);
            if (n->sign=='+') rect(n->x-18,67,7,21,9);
        }
        if ((unsigned)(y-39)<80) {
            unsigned j=(unsigned)(y-39);
            if (x0<=n->x && x1>=n->end) {
                mn_number_line(row+n->x,n->glyph,n->count,j,n->u);
            } else {
                int x=n->x;
                for (int i=0;i<n->count;i++) {
                    int d=n->glyph[i];
                    int dx=(d==10?4:9)*n->u;
                    if (x+dx>x0 && x<x1) mn_digit_line(row+x,d,j,n->u);
                    x+=dx;
                }
            }
        }
        hold_badge(v,n->badge,49);
        text(v->unit,n->unit_x,91,14,3,1,LEFT);
    } else {
        /* Long 5+ digit readings stay exact via the regular bitmap face. */
        int center_x=lcr&&v->part?178:160;
        int available=lcr&&v->part?190:240;
        int zoom=5;
        while (zoom>1 && width(v->value,zoom)>available) --zoom;
        center(v->value,center_x,v->unit[0]?48:60,10,zoom,1);
        center(v->unit,center_x,91,14,3,1);
        hold_badge(v,!lcr&&v->right?26:294,49);
    }
    if (v->status[0]) meter_status(v);
}


static void home_labels(const UiView *v,int i)
{
    static const char *const names[]={"LCR METER","SWEEP","SORTING","VOLTAGE","SETTINGS"};
    int top=43+i*25, on=v->selected==i;
    if (on) select_row(4,top,164,23);
    text(names[i],28,top+4,on?0:10,2,on,LEFT);
}
static void sweep(const UiView *v)
{
    static const char *const name[]={"Hz","100","120","1k","10k","100k"};
    if (y<34) return;
    int i=(y-34)/23, top=34+i*23, on=i==v->selected+1;
    if (on) select_row(3,top,306,22);
    for (int j=0;j<4;j++) {
        const char *s=j?v->sweep[i][j-1]:name[i];
        readout(width(s,0)<=75?s:"--",71+77*j,top+2,on?0:i==0?14:j==0?5:10,RIGHT);
    }
}
static void sort_count(const char *prefix,uint32_t num,int x,int k,int align)
{
    char s[17],*d=s;
    while (*prefix) *d++=*prefix++;
    if (num>9999) memcpy(d,">9k",4);
    else decimal(d,num);
    readout(s,x,37,k,align);
}
static void sorting(const UiView *v)
{
    if (y<58) {
        sort_count("CNT ",v->sort.total,10,5,LEFT);
        sort_count("OK ",v->sort.pass,161,15,CENTER);
        sort_count("NG ",v->sort.total-v->sort.pass,308,7,RIGHT);
        return;
    }
    int uw=width(v->unit,3);
    int h=uw>15?173:183;
    hold_badge(v,h,61);
    if (!v->unit[0]) {
        center(v->value,82,78,10,width(v->value,3)<=143?3:2,1);
        return;
    }
    int w=numeric_width(v->value);
    int u=w>0?(h-uw/2-9)/w:0;
    if (u>4) u=4;
    if (u>=2 && v->value[0]>='0' && v->value[0]<='9')
        digits(v->value,10,68,u,4);
    else readout(v->value,10,80,10,LEFT);
    text(v->unit,h-(uw+1)/2,91,14,3,1,LEFT);
    if(v->sort.ok==SORT_PENDING)text("WAIT",309,68,5,3,1,RIGHT);
    else text(v->sort.ok?"PASS":"FAIL",309,68,v->sort.ok?15:7,3,1,RIGHT);
    readout(width(v->sort.deviation,0)<=114?v->sort.deviation:"--",309,99,10,RIGHT);
}

/* Icons are local paths. Slanted row highlights and text stay independent. */
static void icon(int kind,int t,int k)
{
    if ((unsigned)(y-t)>=18) return;
    int x=29;
#define R(a,b,w,h) rect(x+(a),t+(b),w,h,k)
#define P(a,b,c,d) line(x+(a),t+(b),x+(c),t+(d),k,2)
    switch (kind) {
    case UI_SPEED: R(0,11,3,5); R(6,6,3,10); R(12,1,3,15); break;
    case UI_START:
        P(0,8,8,1); P(8,1,16,8); P(3,8,3,14); P(3,14,13,14);
        P(13,14,13,8); R(7,10,3,5); break;
    case UI_SIDE:
        P(1,9,1,3); P(1,3,14,3); P(14,3,11,0);
        P(14,7,14,13); P(14,13,1,13); P(1,13,4,16); break;
    case UI_LIGHT: {
        static const uint8_t radius[]={0,3,3,4,4,4,3,3,0};
        if (y>=t+4 && y<=t+12) {
            int r=radius[y-t-4];
            rect(x+8-r,y,2*r+1,1,k);
        }
        R(0,7,2,2); R(2,2,2,2); R(7,0,2,2); R(12,2,2,2);
        R(14,7,2,2); R(12,12,2,2); R(7,14,2,2); R(2,12,2,2);
        break;
    }
    case UI_SLEEP:
        P(1,2,15,2); P(15,2,15,11); P(15,11,1,11); P(1,11,1,2);
        R(7,12,2,3); R(4,15,8,2); break;
    case UI_POWER:
        R(7,0,2,8); P(3,3,1,5); P(1,5,1,11); P(1,11,5,15);
        P(5,15,10,15); P(10,15,14,11); P(14,11,14,5); P(14,5,12,3);
        break;
    case UI_CAL:
        for (int a=1;a<14;a+=6) { R(a,1,2,15); R(a-2,a==7?10:4,6,3); }
        break;
    case UI_RESET:
        P(0,7,4,2); P(4,2,11,2); P(11,2,15,6); P(15,6,15,10);
        P(15,10,11,14); P(11,14,5,14); R(0,2,2,7); R(0,7,7,2); break;
    case UI_METHOD:
        for (int a=0;a<15;a+=5) { P(a,11,a,7); P(a,7,a+2,5); P(a+2,5,a+5,7); }
        R(15,7,2,6); break;
    case UI_SOUND:
        R(0,6,4,6);
        for (int i=0;i<5;i++) R(3+i,6-i,1,6+2*i);
        P(11,5,13,7); P(13,7,13,9); P(13,9,11,11); break;
    case UI_USB:
        R(7,0,2,16); P(7,12,2,8); P(7,9,12,5);
        R(6,0,4,2); R(1,6,4,3); R(11,3,4,3); R(6,14,4,3); break;
    default: text("i",x+3,t+1,k,2,1,LEFT); break;
    }
#undef R
#undef P
}
static void settings(const UiView *v,int first)
{
    if (v->count>5) {
        rect(311,35,3,131,2);
        rect(311,35+(first*131+v->count/2)/v->count,3,655/v->count,6);
    }
    if (y<33 || y>=168) return;
    int i=(y-33)/27, top=33+27*i, on=v->selected==i+first;
    if(i+first>=v->count)return;
    const UiItem *item=v->item+i;
    if (on) select_row(2,top,300,25);
    icon(item->icon,top+4,on?0:14);
    const char *val=item->value[0]?item->value:">";
    if (item->icon==UI_START && !strcmp(val,"MAIN PAGE")) val="MAIN";
    int nz=width(item->name,2)+width(val,2)<=231?2:1;
    text(item->name,57,top+(nz==1?9:5),on?0:10,nz,on,LEFT);
    text(val,292,top+5,on?0:5,2,on,RIGHT);
}
static void choice(const UiView *v,int first)
{
    int n=v->count>5?5:v->count;
    int p=n==5?27:n==4?30:35;
    int base=101-n*p/2;
    if (y<base || y>=base+n*p) return;
    int i=(y-base)/p, top=base+i*p, on=v->selected==i+first;
    const char *s=v->item[i].name;
    int z=n<=4 && width(s,3)<=196?3:2;
    if (on) select_row(22,top,267,p-2);
    text(s,57,top+(p-z*7-2)/2,on?0:10,z,on,LEFT);
    if (v->saved==i+first) {
        int mid=top+(p+1)/2;
        line(258,mid,262,mid+4,on?0:14,3);
        line(262,mid+4,270,mid-5,on?0:14,3);
    }
}
static void brightness(const UiView *v)
{
    char val[6];
    decimal(val,(v->selected+1)*10);
    int w=numeric_width(val)*6;
    digits(val,(320-w-49)/2,48,6,5);
    text("%",(320+w-49)/2+11,82,14,3,1,LEFT);
    rect(0,123,320,49,1);
    for (int i=0;i<10;i++) {
        int x=18+29*i,on=i<=v->selected;
        slash(x,136,25,22,on?9:2,7);
        if (on) slash(x,136,25,3,10,1);
    }
}
static void about(void)
{
    static const char *const label[]={"BOOTLOADER","FIRMWARE","VERSION"};
    static const char *const val[]={"FNIRSI","VLASOVLAB",UI_VERSION};
    for (int i=0;i<3;i++) {
        text(label[i],13,43+i*27,5,2,0,LEFT);
        readout(val[i],306,42+i*27,i==1?14:10,RIGHT);
    }
    rect(0,124,W,48,1);
    for (int i=0;i<3;i++) {
        slash(11+i*9,137,6,21,i==0?6:i==1?8:9,8);
        slash(285+i*9,137,6,21,i==0?9:i==1?8:6,8);
    }
    center("MIAMI NIGHTS",160,139,6,3,1);
    center("MIAMI NIGHTS",160,136,9,3,1);
}
static void dialog_line(const char *s,int top,int ink,int bold)
{
    if ((unsigned)(y-top)>=17) return;
    const char *digit=s;
    while (*digit && (*digit<'0' || *digit>'9')) ++digit;
    if (*digit && width(s,0)<=314) readout(s,160,top,ink,CENTER);
    else center(s,160,top,ink,width(s,2)<=314?2:1,bold);
}
static void dc_banner(const char *title,const char *hint)
{
    // Three paint bands and a stepped shadow, all in the native palette.
    // The title and warning are static so a fault never needs a frame timer.
    int dy=y-43;
    if((unsigned)dy<52){
        int x=42-dy/3;
        if(dy>=6)rect(x+3,y,252,1,2);
        if(dy>=4)rect(x+1,y,252,1,3);
        if(dy<46){
            int fill=dy<2?7:dy>=43?5:STRIPE_RED;
            rect(x,y,252,1,fill);
            for(int i=0;i<3;i++){
                int ink=i==0?STRIPE_YELLOW:i==1?STRIPE_ORANGE:STRIPE_RED;
                rect(x-9-8*i,y,6,1,dy>=43?3:ink);
                rect(x+255+8*i,y,6,1,dy>=43?3:ink);
            }
        }
    }
    center(title,161,57,7,3,1);
    center(title,160,55,0,3,1);
    // Speed lines stop short of the instruction.
    for(int i=-1;i<=1;i++){
        int w=i?27:40;
        rect(56-w,109+4*i,w,2,i?2:3);
        rect(264,109+4*i,w,2,i?2:3);
    }
    center(hint,160,103,10,2,1);
}
static void dialog(const UiView *v)
{
    const char *s=v->dialog.line1, *t=v->dialog.line2;
    if(v->dialog.danger){
        dc_banner(s,t);
        rect(0,132,W,1,3);
        if(v->field[0][0]){
            center(v->field[1],82,135,5,2,0);
            center(v->field[0],82,153,STRIPE_YELLOW,2,1);
            center(v->status,243,145,14,2,1);
        }else center(v->status,160,145,14,2,1);
        return;
    }
    dialog_line(s,53,10,1);
    dialog_line(t,87,5,0);
    if(v->status[0])center(v->status,160,132,14,2,1);
    for (int i=0;i<2;i++) {
        s=v->dialog.button[i];
        if (!*s) continue;
        int x=6+157*i,on=v->selected==i;
        if (on) select_row(x,126,140,31);
        center(s,x+79,134,on?0:10,2,on);
    }
}
static void menu(const UiView *v)
{
    int first=(int)ui_first(v->selected,v->count);
    if (y<30) {
        if (v->page==UI_ABOUT) head(v,"ABOUT","LCR-ST2");
        else if (v->page==UI_DIALOG) head(v,v->title,NULL);
        else {
            char tag[9];
            char *p=decimal(tag,v->selected+1);
            *p++='/'; decimal(p,v->count);
            head(v,v->page==UI_SETTINGS?"SETTINGS":v->title,tag);
        }
        return;
    }
    switch (v->page) {
    case UI_SETTINGS: case UI_TOOL_LIST: settings(v,first); break;
    case UI_CHOICE: choice(v,first); break;
    case UI_BRIGHT: brightness(v); break;
    case UI_ABOUT: about(); break;
    case UI_DIALOG: dialog(v); break;
    }
}

/* Shared event instrument face. Keep the display data in UiView so that a
 * new measurement between scanlines cannot change half of a digit. */
static void instrument(const UiView *v)
{
    const int t=v->page==UI_TIMER;
    if(y<30){
        if(v->page==UI_CONTACT)head(v,v->title,NULL);
        else voltage_band(v,v->title);
        int k=v->tool.ink;
        if(!k)k=5;
        slash(143,5,80,20,k,8);
        center(v->status,179,8,0,2,1);
        int ink=v->tool.sound?14:4;
        rect(234,12,4,6,ink);
        for(int i=0;i<5;i++)rect(237+i,12-i,1,6+2*i,ink);
        if(v->tool.sound){
            line(245,11,248,14,ink,2);line(248,15,245,18,ink,2);
        }else line(234,22,247,7,5,2);
    }else if(y<86){
        const char *s=v->value;
        if(*s=='-')s++;
        if(v->unit[0] && *s>='0' && *s<='9'){
            int sign=s!=v->value?16:0;
            int u=4;
            while(u>2 && sign+numeric_width(s)*u+width(v->unit,3)+7>195)--u;
            int x=10+sign;
            if(sign)rect(8,58,13,5,9);
            digits(s,x,37,u,4);
            text(v->unit,x+numeric_width(s)*u+7,58,14,3,1,LEFT);
        }else{
            text(v->value,10,43,10,4,1,LEFT);
            if(v->unit[0])text(v->unit,18+width(v->value,4),53,14,3,1,LEFT);
        }
        slash(208,40,2,37,3,10);
        center(t?"INPUT":v->page==UI_CONTACT?(v->tool.find?"RETURNS":"BREAKS"):"EVENTS",261,40,5,2,0);
        if(t || width(v->tool.count,3)>105)readout(v->tool.count,261,60,10,CENTER);
        else center(v->tool.count,260,58,10,3,1);
    }else if(y<104){
        center(v->tool.limits,160,86,5,2,0);
    }else if(y<147){
        rect(0,104,W,1,3);
        for(int i=0;i<3;i++){
            int x=53+i*107;
            const char *lab=i==2?v->mode:v->label[i];
            const char *val=i==2?v->tool.duration:v->field[i];
            center(lab,x,109,i==2?9:14,2,0);
            char tmp[24];
            val=compact(tmp,val,101);
            if(width(val,0)>101)center(val,x,130,10,1,1);
            else readout(val,x,126,10,CENTER);
            if(i)rect(i*107-1,111,1,30,3);
        }
    }else{
        rect(0,147,W,25,1);
        slash(-3,147,166,25,9,10);
        slash(166,147,5,25,8,10);
        slash(174,147,4,25,6,10);
        center(v->tool.action,77,152,0,2,1);
        center(v->held?"TO RESUME":"LONG SETUP",247,152,10,2,0);
    }
}


/* A dirty band is a half-open rectangle. The bus is synchronous, so the
 * RGB buffer may be reused immediately. No pixel checksum collisions. */
typedef struct { int x0,x1,y0,y1; } Band;
static Band dirty_body(const UiView *v,const Number *n)
{
    Band all={0,W,30,130}, none={0,0,0,0};
    if (v->subdued!=prev.subdued || v->part!=prev.part || v->reversed!=prev.reversed ||
        memcmp(v->unit,prev.unit,sizeof v->unit) ||
        memcmp(v->status,prev.status,sizeof v->status)) return all;
    if (v->page==UI_SORT && memcmp(&v->sort,&prev.sort,sizeof v->sort)) return all;
    if (v->held!=prev.held || ((v->dc_warn^prev.dc_warn)&1) ||
        current_badge(v)!=current_badge(&prev)) {
        if (n->count && n->badge>=13 && n->badge<=W-13 && v->page!=UI_SORT &&
            !memcmp(v->value,prev.value,sizeof v->value))
            return (Band){n->badge-13,n->badge+13,49,74};
        return all;
    }
    if (!memcmp(v->value,prev.value,sizeof v->value)) return none;
    if (!n->count || v->page==UI_SORT) return all;
    Number old=number(&prev);
    if (n->count!=old.count || n->sign!=old.sign || n->x!=old.x ||
        n->u!=old.u || n->end!=old.end || n->unit_x!=old.unit_x) return all;
    Band b={W,0,39,119};
    int x=n->x;
    for (int i=0;i<n->count;i++) {
        int point=n->glyph[i]==10;
        if (point!=(old.glyph[i]==10)) return all;
        if (n->glyph[i]!=old.glyph[i]) {
            if (b.x0>x) b.x0=x;
            b.x1=x+(point?2:8)*n->u;
        }
        x+=(point?4:9)*n->u;
    }
    return b.x0<b.x1?b:none;
}
#include "plot.inc"
#include "wave.inc"
static int emit_palette(int x0,int x1,const uint16_t *palette,const uint8_t *indices)
{
    for (int x=x0;x<x1;x++) transfer[x]=palette[indices[x]];
    return ui_write_line((unsigned)x0,(unsigned)y,transfer+x0,(unsigned)(x1-x0));
}
static int emit(int x0,int x1)
{
    for(int x=x0;x<x1;x++)transfer[x]=mn_palette[row[x]];
    return ui_write_line((unsigned)x0,(unsigned)y,transfer+x0,(unsigned)(x1-x0));
}
// Remap only the number span. Keep the five original colour bands, sign,
// decimal point and shadow. Never recolour the symbol, units or HOLD.
static int muted_line(int x0,int x1,const Number *n){
    static const uint16_t steps[]={0x52ab,0x632d,0x73af,0x8411,0x9cd4};
    int lo=n->count ? n->x-(n->sign?25:0) : 76;
    int hi=n->count ? n->end : W;
    for(int x=x0;x<x1;x++){
        unsigned k=row[x];
        uint16_t ink=mn_palette[k];
        if(x>=lo && x<hi){
            if(k>=6 && k<=10)ink=steps[k-6];
            else if(k==3)ink=0x2946;
        }
        transfer[x]=ink;
    }
    return ui_write_line((unsigned)x0,(unsigned)y,transfer+x0,(unsigned)(x1-x0));
}
void ui_invalidate(void)
{
    valid=0;
}
static int splash(const uint8_t *stream,size_t length,const uint16_t *palette)
{
    size_t pos=0;
    // Delta runs keep pixels from the previous row in transfer[].
    for (unsigned line=0;line<H;line++) {
        if (!st2_decode_line(stream,length,&pos,palette,transfer)) return 0;
        // Keep the delta decoder's previous line intact. Only the startup
        // artwork has a license plate and release plaque.
        int plate=line>=126 && line<133;
        if (stream==turbo_palms_rle && (plate || (line>=144 && line<158))) {
            unsigned x0=plate?217:11, n=plate?18:70;
            memcpy(scene,transfer+x0,n*sizeof *transfer);
            memset(row+x0,0,n);
            y=(int)line;
            if (plate) center("VL",226,126,1,1,0);
            else center(ST2_TITLE,46,144,1,2,0);
            for (unsigned j=x0;j<x0+n;j++)
                transfer[j]=(row[j]!=0) != plate ? 0xa7ff : 0x1044;
            if (!ui_write_line(0,line,transfer,W)) return 0;
            memcpy(transfer+x0,scene,n*sizeof *transfer);
        } else if (!ui_write_line(0,line,transfer,W)) return 0;
    }
    return pos==length;
}
int ui_farewell(uint32_t pick)
{
    const MnOffScene *scene=&mn_off_scenes[pick%MN_OFF_COUNT];
    ui_invalidate();
    return splash(scene->stream,scene->length,scene->palette);
}
static int render_frame(const UiView *v)
{
    int page=v->page;
    int full=!valid || page!=prev.page || prev.right!=v->right;
    prepare_font();
    if (page==UI_BOOT) {
        return !full || splash(turbo_palms_rle,sizeof turbo_palms_rle,turbo_palms_palette);
    } else if (page==UI_HOME) {
        if (!full && prev.selected==v->selected) return 1;
        unsigned pos=0;
        memset(scene,0,sizeof scene);
        for (y=0;y<H;y++) {
            pos=mn_atlas_next(pos,scene);
            if (!pos) return 0;
            if (y<43 || y>=168) {
                if (full && !emit_palette(0,W,mn_home_palette,scene)) return 0;
                continue;
            }
            int i=(y-43)/25;
            if (!full && i!=v->selected && i!=prev.selected) continue;
            /* Keep the D30 predictor intact while drawing the dynamic list. */
            int width=full?W:176;
            memcpy(row,scene,width);
            home_labels(v,i);
            if (!emit_palette(0,width,mn_home_palette,row)) return 0;
        }
    } else if(page==UI_SCOPE){
        int header_changed=full || v->held!=prev.held || v->focus!=prev.focus ||
            v->battery!=prev.battery || v->external!=prev.external || v->charging!=prev.charging ||
            v->usb!=prev.usb || strcmp(v->mode,prev.mode) || strcmp(v->unit,prev.unit);
        int graph=full || memcmp(&v->plot,&prev.plot,sizeof v->plot) || strcmp(v->status,prev.status);
        int stats=full || v->held!=prev.held || v->plot.trace!=prev.plot.trace ||
            memcmp(v->field,prev.field,sizeof v->field);
        int footer=full || v->held!=prev.held || v->focus!=prev.focus || v->plot.axis!=prev.plot.axis ||
            memcmp(v->label,prev.label,sizeof v->label);
        for(y=0;y<H;y++){
            if(!(y<30?header_changed:y<123?graph:y<143?stats:footer))continue;
            memset(row,0,W);
            osc_line(v);
            if(!emit(0,W))return 0;
        }
    } else if (page==UI_TREND) {
        int head_change=full || v->focus!=prev.focus || v->plot.axis!=prev.plot.axis || v->held!=prev.held || strcmp(v->value,prev.value) ||
            v->battery!=prev.battery || v->external!=prev.external ||
            v->charging!=prev.charging || v->usb!=prev.usb || v->plot.window!=prev.plot.window;
        int scale_change=full || v->level!=prev.level || v->plot.axis!=prev.plot.axis || strcmp(v->status,prev.status) ||
            memcmp(v->plot.scale,prev.plot.scale,sizeof v->plot.scale);
        int chart_change=full || memcmp(&v->plot,&prev.plot,sizeof v->plot);
        int labels=full || v->plot.window!=prev.plot.window;
        int bottom=full || v->held!=prev.held || v->plot.trace!=prev.plot.trace ||
            memcmp(v->field,prev.field,sizeof v->field);
        for(y=0;y<H;y++){
            if(!(y<30?head_change:y<125?chart_change || scale_change:y<143?labels:bottom))continue;
            memset(row,0,W);
            plot_line(v);
            int crop=y>=30 && y<125 && !scale_change;
            if (!emit(crop?PLOT_X:0,crop?PLOT_X+PLOT_WIDTH:W)) return 0;
        }
    } else if (page>=UI_WATCH && page<=UI_CONTACT) {
        int head_change=full || v->held!=prev.held || v->battery!=prev.battery || v->usb!=prev.usb ||
            v->charging!=prev.charging || v->external!=prev.external ||
            v->tool.ink!=prev.tool.ink || v->tool.sound!=prev.tool.sound ||
            strcmp(v->status,prev.status);
        int main_change=full || strcmp(v->value,prev.value) || strcmp(v->unit,prev.unit) ||
            v->tool.find!=prev.tool.find || strcmp(v->tool.count,prev.tool.count);
        int footer_change=full || memcmp(v->field,prev.field,sizeof v->field) ||
            v->tool.find!=prev.tool.find || strcmp(v->mode,prev.mode) || strcmp(v->tool.duration,prev.tool.duration);
        int keys_change=full || strcmp(v->tool.action,prev.tool.action);
        for(y=0;y<H;y++){
            if(!(y<30?head_change:y<86?main_change:y<104?full ||
                    strcmp(v->tool.limits,prev.tool.limits):y<147?footer_change:keys_change))continue;
            memset(row,0,W);
            instrument(v);
            if (!emit(0,W)) return 0;
        }
    } else if (page>=UI_LCR && page<=UI_SORT) {
        int head_change=full || v->hyb!=prev.hyb || v->focus!=prev.focus || v->freq!=prev.freq ||
            v->level!=prev.level || memcmp(v->mode,prev.mode,sizeof v->mode) ||
            ((page==UI_SWEEP || page==UI_VOLT) && v->held!=prev.held);
        if (head_change || v->battery!=prev.battery || v->usb!=prev.usb ||
            v->charging!=prev.charging || v->external!=prev.external) {
            for (y=0;y<30;y++) {
                header(v);
                if (!emit(head_change?0:259,W)) return 0;
            }
        }
        if (page==UI_SWEEP) {
            for (y=30;y<H;y++) {
                if (!full) {
                    if (y<34) continue;
                    int i=(y-34)/23;
                    if (i!=v->selected+1 && i!=prev.selected+1 &&
                        !memcmp(v->sweep[i],prev.sweep[i],sizeof v->sweep[i])) continue;
                }
                memset(row,0,W);
                sweep(v);
                if (!emit(0,W)) return 0;
            }
        } else {
            Number n=number(v);
            Band b=full?(Band){0,W,30,130}:dirty_body(v,&n);
            for (y=b.y0;y<b.y1;y++) {
                /* Only the transmitted interval needs a clean background. */
                memset(row+b.x0,0,(size_t)(b.x1-b.x0));
                if (page==UI_SORT) sorting(v);
                else reading(v,&n,b.x0,b.x1);
                if (page==UI_LCR && v->subdued && v->unit[0] &&
                    (n.count ? (y>=39 && y<119) : (y>=48 && y<90))) {
                    if(!muted_line(b.x0,b.x1,&n))return 0;
                } else if (!emit(b.x0,b.x1)) return 0;
            }
            int left=memcmp(v->field[0],prev.field[0],sizeof v->field[0]) ||
                (page==UI_DIODE && v->if_alert!=prev.if_alert) ||
                memcmp(v->label[0],prev.label[0],sizeof v->label[0]);
            int right=memcmp(v->field[1],prev.field[1],sizeof v->field[1]) ||
                (page==UI_DIODE && strcmp(v->vr,prev.vr)) ||
                v->dc_warn!=prev.dc_warn ||
                memcmp(v->label[1],prev.label[1],sizeof v->label[1]) ||
                (page==UI_SORT && v->focus!=prev.focus);
            if (full || left || right) {
                int whole=full || page==UI_DIODE;
                for (y=whole?130:133;y<(whole?H:170);y++) {
                    footer(v);
                    if (!emit(whole||left?0:165,whole||right?W:148)) return 0;
                }
            }
        }
    } else {
        for (y=0;y<H;y++) {
            memset(row,0,W);
            if (page!=UI_OFF) menu(v);
            if (!emit(0,W)) return 0;
        }
    }
    return 1;
}
int ui_render(const UiView *v)
{
    if (valid && !memcmp(v,&prev,sizeof prev)) return 1;
    // A partial frame can match neither the prior nor the new view.
    if (!render_frame(v)) {
        ui_invalidate();
        return 0;
    }
    prev=*v;
    valid=1;
    return 1;
}
