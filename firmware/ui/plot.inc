/* Axes, live envelope and inspection cursor, rendered one scanline at a
 * time. top[] and bottom[] are identical for AVG and LIVE. */
enum { PLOT_X=63, PLOT_Y=37, PLOT_END=PLOT_HEIGHT-1 };
static void axis_text(const char *s,int x,int top,int ink,int align){
    if((unsigned)(y-top)>=11)return;
    static const uint8_t rows[]={0,0,1,2,2,3,4,4,5,6,6};
    int w=8*(int)strlen(s)-1;
    if(align==CENTER)x-=w/2;
    if(align==RIGHT)x-=w;
    while(*s){
        const uint8_t *g=mn_small+7*ascii[(unsigned char)*s++ & 127];
        unsigned bits=g[rows[y-top]];
        for(unsigned j=0;j<7;j++)
            if(bits&(16u>>((j*5+2)/7)))rect(x+j,y,1,1,ink);
        x+=8;
    }
}
static int pixel_y(int pos){
    return pos==PLOT_HIGH?0:pos==PLOT_LOW?PLOT_END:pos;
}
static void plot_trace(const UiPlot *b,int h){
    int prev_top=PLOT_NONE,prev_bottom=0;
    for(int i=0;i<PLOT_WIDTH;i++){
        int x=PLOT_X+i;
        if(b->top[i]==PLOT_NONE){prev_top=PLOT_NONE;continue;}
        int top=pixel_y(b->top[i]),bottom=pixel_y(b->bottom[i]);
        int from=top,to=bottom;
        // Join consecutive intervals only. Gaps remain unpainted.
        if(prev_top!=PLOT_NONE){
            if(prev_bottom<from)from=prev_bottom;
            if(prev_top>to)to=prev_top;
        }
        if(h>=from && h<=to)row[x]=14;
        else if(h==to+1)row[x]=13;
        if((b->top[i]==PLOT_HIGH && h<2) || (b->bottom[i]==PLOT_LOW && h>=PLOT_END-1))
            row[x]=8;
        prev_top=top;prev_bottom=bottom;
    }
}
static void plot_stat(const char *tag,const char *s,int x,int end,int ink){
    text(tag,x,151,ink,2,1,LEFT);
    char tmp[24];
    const char *value=compact(tmp,s,end-x-40);
    if(width(value,0)>end-x-40)axis_text(value,end,152,10,RIGHT);
    else readout(value,end,149,10,RIGHT);
}
static void plot_line(const UiView *v){
    static const char *const window[]={"10s","1m","5m","2s"};
    static const char *const mode[]={"AUTO","FIX","REL"};
    static const char *const ticks[4][6]={
        {"-10s","-8","-6","-4","-2","0"},
        {"-60s","-48","-36","-24","-12","0"},
        {"-5m","-4","-3","-2","-1","0"},
        {"-2s","-1.6","-1.2","-0.8","-0.4","0"}
    };
    const UiPlot *b=&v->plot;
    if(y<30){
        voltage_band(v,v->held?"HOLD":"TREND");
        if(v->held)readout(v->value,165,6,9,CENTER);
        else{
            if(v->focus==1)slash(102,0,46,29,9,9);
            if(v->focus==2)slash(154,0,44,29,9,9);
            axis_text(window[b->window],121,9,v->focus==1?0:10,CENTER);
            axis_text(mode[b->axis],172,9,v->focus==2?0:14,CENTER);
            char live[12]={0};
            unsigned n=strlen(v->value);
            if(n>=2 && v->value[n-1]=='V')n-=2;
            if(n>7)n=7;
            memcpy(live,v->value,n);
            axis_text(live,255,9,10,RIGHT);
        }
        return;
    }
    if(y>=143){
        memset(row,y==143?3:1,W);
        if(b->trace==TRACE_LIVE){
            // The widest signed value "-30.000 V" is 159 px at 3x.
            axis_text(v->held?"CURSOR":"LIVE",9,152,14,LEFT);
            center(v->field[0],149,147,10,3,0);
            axis_text(v->field[1],311,152,5,RIGHT);
            return;
        }
        plot_stat(b->trace==TRACE_AVG?"AVG":"MIN",v->field[0],6,149,b->trace==TRACE_AVG?14:7);
        slash(161,148,3,18,3,6);
        if(b->trace==TRACE_AVG)readout(v->field[1],240,149,5,CENTER);
        else plot_stat("MAX",v->field[1],170,314,9);
        return;
    }
    if(y>=125){
        for(int i=0;i<6;i++)axis_text(ticks[b->window][i],PLOT_X+50*i,127,5,CENTER);
        return;
    }
    for(int j=0;j<3;j++)
        axis_text(b->scale[j],56,PLOT_Y-5+40*j,10,RIGHT);
    if(v->level && !v->held)axis_text(v->level==1?"LIGHT":"SOFT",56,52,14,RIGHT);
    else axis_text(mode[b->axis],56,52,5,RIGHT);
    axis_text(v->status,56,92,b->trigger==PLOT_NONE?5:7,RIGHT);
    int h=y-PLOT_Y;
    if(h<0 || h>PLOT_END+3)return;
    rect(PLOT_X-2,y,1,1,3);
    for(int i=0;i<6;i++){
        int x=PLOT_X-1+i*50;
        if(h>=PLOT_END || !(h%3))row[x]=h>PLOT_END?5:3;
    }
    if(h>PLOT_END)return;
    if(!(h%20))for(int x=0;x<PLOT_WIDTH;x++){
        if(h==PLOT_END || h==0 || !(x%3))row[PLOT_X+x]=(h==40?3:2);
    }
    if(h==b->high || h==b->low){
        for(int i=0;i<PLOT_WIDTH;i++)if(i%8<5)row[PLOT_X+i]=6;
    }
    if(b->trigger!=PLOT_NONE && h%5<3)row[PLOT_X+b->trigger]=7;
    plot_trace(b,h);
    if(b->cursor!=PLOT_NONE){
        int x=PLOT_X+b->cursor;
        if(b->top[b->cursor]==PLOT_NONE || h<pixel_y(b->top[b->cursor]) ||
           h>pixel_y(b->bottom[b->cursor]))row[x]=9;
        if(h<=3 || h>=PLOT_END-3){
            int r=h<4?3-h:h-(PLOT_END-3);
            // Contain the marker in the incremental chart rectangle.
            int left=x-r<PLOT_X?PLOT_X:x-r;
            int end=x+r>=PLOT_X+PLOT_WIDTH?PLOT_X+PLOT_WIDTH-1:x+r;
            rect(left,y,end-left+1,1,9);
        }
    }
}
