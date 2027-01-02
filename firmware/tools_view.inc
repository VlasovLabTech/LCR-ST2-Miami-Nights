/* All numeric fields here are bounded integers. No printf or heap. */
static char *fixed(char *dst,int32_t x,unsigned places){
    char tmp[14];
    unsigned n=0;
    if(x<0){*dst++='-';x=-x;}
    do{
        if(places && n==places)tmp[n++]='.';
        tmp[n++]='0'+x%10;x/=10;
    }while(x || n<=places);
    while(n)*dst++=tmp[--n];
    *dst=0;
    return dst;
}
static void voltagelabel(char *dst,float volts){
    if(!(fabsf(volts)<=30.f)){strcpy(dst,"--");return;}
    char *p=fixed(dst,(int)(volts*1000.f+(volts<0?-.5f:.5f)),3);
    strcpy(p," V");
}
static void ohms(char *dst,float z){
    if(!(z>=0 && z<10000)){strcpy(dst,"OL");return;}
    unsigned places=z<100?2:1;
    strcpy(fixed(dst,(int)(z*(places==2?100:10)+.5f),places)," Ω");
}
static void duration(uint32_t ms,char *dst,char *unit){
    if(ms==UINT32_MAX){strcpy(dst,"GAP");return;}
    if(!ms){strcpy(dst,"0");strcpy(unit,"ms");return;}
    if(ms<10000){fixed(dst,ms,0);strcpy(unit,"ms");}
    else if(ms<100000){fixed(dst,(ms+5)/10,2);strcpy(unit,"s");}
    else if(ms<1000000){fixed(dst,(ms+50)/100,1);strcpy(unit,"s");}
    else if(ms<60000000){fixed(dst,(ms+500)/1000,0);strcpy(unit,"s");}
    else {fixed(dst,ms/60000,0);strcpy(unit,"min");}
}
static void option_text(char *dst,unsigned k,int x){
    static const char *const axes[]={"AUTO","FIXED","RELATIVE"};
    static const char *const watch_mode[]={"OFF","LINES","AUTO HOLD"};
    static const char *const response[]={"SYSTEM","FAST","ADAPTIVE","PRECISION"};
    static const char *const traces[TRACE_MODES]={"MIN/MAX","AVG","LIVE"};
    static const char *const trend_lpf[]={"OFF","LIGHT","SOFT"};
    if(k==LPF)strcpy(dst,x?"ON":"OFF");
    else if(k==TREND_LPF)strcpy(dst,trend_lpf[x]);
    else if(k==V_SPEED)strcpy(dst,response[x]);
    else if(k==V_STATS)strcpy(dst,"OPEN");
    else if(k>=TIME_DIV)strcpy(dst,wave_option_text(k-TIME_DIV,x));
    else if(voltage(k))strcpy(fixed(dst,x,2)," V");
    else if(k==PLOT)strcpy(dst,traces[x]);
    else if(k==AXIS)strcpy(dst,axes[x]);
    else if(k==SPAN)strcpy(fixed(dst,trend_spans[x],3)," V");
    else if(k==TRIGGER)strcpy(dst,watch_mode[x]);
    else if(k==LIMIT)strcpy(fixed(dst,x,0)," Ω");
    else if(k==CONTACT_FREQ)strcpy(dst,x?"10 kHz":"1 kHz");
    else if(k==FIND_CONTACT)strcpy(dst,x?"RETURN":"BREAK");
    else if(k==RISE)strcpy(dst,x?"2X BASE":"OFF");
    else if(k==DELAY || k==BREAK_DELAY){
        if(x)strcpy(fixed(dst,k==BREAK_DELAY?break_ms(x):delays[x],0)," ms");
        else strcpy(dst,"INSTANT");
    }else if(k==VOLUME){
        if(x)strcpy(fixed(dst,x*10,0),"%");
        else strcpy(dst,"OFF");
    }else if(k==REPEAT)strcpy(dst,x?"REPEAT":"SINGLE");
    else strcpy(dst,x?"FIRST":"ALL");
}
static void setup_view(UiView *v){
    unsigned n;
    const uint8_t *list=rows(&n);
    if(a.dialog==TOOL_EDIT){
        unsigned k=list[a.edit_row];
        v->page=UI_DIALOG;
        strcpy(v->title,labels[k]);
        option_text(v->dialog.line1,k,a.edit_value);
        if(voltage(k)){
            strcpy(v->dialog.line2,"STEP ");
            char *p=fixed(v->dialog.line2+5,increments[a.step],2);
            strcpy(p," V  LONG PRESS");
        }else if(k==V_SPEED && voltage_raw())strcpy(v->dialog.line2,"LOW PASS IS OFF");
        else if(k==TREND_LPF)strcpy(v->dialog.line2,a.edit_value==1?"TAU 5 ms":a.edit_value?"TAU 10 ms":"NO SMOOTHING");
        else if(k==PLOT)strcpy(v->dialog.line2,a.edit_value==TRACE_LIVE?"LATEST VOLTAGE":
            a.edit_value==TRACE_AVG?"MEAN VOLTAGE":"RAW PEAKS");
        else if(k==CONTACT_FREQ)strcpy(v->dialog.line2,a.edit_value?"0.4 ms PER PAIR":"4 ms PER PAIR");
        else if(k==BREAK_DELAY)strcpy(v->dialog.line2,cfg.tools.contact_slow?"4 ms PER PAIR":"0.4 ms PER PAIR");
        else if(k==FIND_CONTACT)strcpy(v->dialog.line2,a.edit_value?"OPEN TO CLOSED":"CLOSED TO OPEN");
        else if(k==RISE)strcpy(v->dialog.line2,a.edit_value?"MIN RISE 0.5 Ω":"LIMIT ONLY");
        else if(k==Y_DIV)strcpy(v->dialog.line2,"AUTO OR ZERO CENTERED");
        else if(k==GAIN)strcpy(v->dialog.line2,"J1 INPUT GAIN");
        else if(k==SYNC)strcpy(v->dialog.line2,"AUTO MIDPOINT");
        else if(k==RESET_SCOPE)strcpy(v->dialog.line2,"RESTORE SCOPE DEFAULTS");
        else strcpy(v->dialog.line2,k==VOLUME?"SYSTEM VOLUME":"TURN TO CHANGE");
        strcpy(v->dialog.button[0],"SAVE");
        strcpy(v->dialog.button[1],"MENU BACK");
        return;
    }
    v->page=UI_TOOL_LIST;
    v->count=n;v->selected=a.edit_row;
    strcat(v->title," SETUP");
    unsigned first=ui_first(v->selected,n);
    for(unsigned i=0;i<5 && first+i<n;i++){
        UiItem *p=&v->item[i];
        unsigned k=list[first+i];
        strcpy(p->name,labels[k]);
        option_text(p->value,k,option(k));
        p->icon=k==VOLUME?UI_SOUND:k==DELAY || k==BREAK_DELAY?UI_SPEED:
                k==FIRST || k==ONCE || k==REPEAT?UI_METHOD:UI_SIDE;
    }
}
void tool_view(UiView *v){
    bool c=a.page==UI_CONTACT,timer_page=a.page==UI_TIMER;
    const ToolConfig *t=&cfg.tools;
    bool find=c && (t->contact_options&CONTACT_RETURN);
    const ToolRun *r=&a.run;
    strcpy(v->title,a.page==UI_VOLT?"VOLTAGE":a.page==UI_SCOPE?"SCOPE":a.page==UI_TREND?"TREND":c?"CONTACT":timer_page?"TIMER":"WATCH");
    if(a.dialog){setup_view(v);return;}
    const char *status="READY";
    switch(r->phase){
    case SEEK:status=find?"OPEN":c?"CLOSE":"WAIT";break;
    case ARMED:status="ARMED";break;
    case ACTIVE:status=find?"FOUND":c?"BREAK":timer_page?"RUN":r->side==BELOW?"LOW":"HIGH";break;
    case DONE:status="DONE";break;
    case PAUSED:status="STOP";break;
    }
    strcpy(v->status,!a.source?"NO CAL":a.held?"HOLD":status);
    v->tool.ink=!a.source?7:a.held?9:r->phase==ACTIVE?(find?15:timer_page?14:7):
        r->phase==DONE?9:r->phase==ARMED?15:5;
    v->tool.sound=cfg.opt[SOUND] && cfg.profile>=AUDIO_A;
    v->tool.find=find;
    strcpy(v->tool.action,a.held?"HOLD":monitoring()?"PRESS STOP":
           r->phase==READY?"PRESS START":"PRESS RESET");
    char count[12],num[12]={0},unit[8]={0};
    if(r->events>999999)strcpy(count,">999k");
    else fixed(count,r->events,0);
    bool timed=r->events || r->phase==ACTIVE;
    if(timer_page && r->events && !r->duration && r->phase!=ACTIVE)strcpy(num,"1 STEP");
    else if(c && timed && r->tenth && r->duration<100){
        fixed(num,r->duration*10+r->tenth,1);strcpy(unit,"ms");
    }else if(timed)duration(r->duration,num,unit);
    else strcpy(num,"--");
    const char *wait=a.live.status==M_OPEN?"OPEN":a.live.status==M_LIMIT?"OL":"--";
    bool good=valid_result();
    if(timer_page){
        strcpy(v->value,num);strcpy(v->unit,unit);
        if(good)voltagelabel(v->tool.count,a.live.value);
        else strcpy(v->tool.count,wait);
        strcpy(v->tool.limits,t->start<t->stop?"RISING":"FALLING");
        strcat(v->tool.limits,t->repeat?"   REPEAT":"   SINGLE");
        strcpy(v->label[0],"START");strcpy(v->label[1],"STOP");
        option_text(v->field[0],FROM,t->start);
        option_text(v->field[1],TO,t->stop);
        strcpy(v->mode,"COUNT");strcpy(v->tool.duration,count);
        return;
    }
    strcpy(v->tool.count,count);
    if(!good)strcpy(v->value,wait);
    else if(c){
        float z=a.live.value;
        if(z>=10000)strcpy(v->value,"OL");
        else{
            fixed(v->value,(int)(z*(z<100?100:1)+.5f),z<100?2:0);
            strcpy(v->unit,"Ω");
        }
    }else{
        float x=a.live.value;
        fixed(v->value,(int)(x*1000.f+(x<0?-.5f:.5f)),3);
        strcpy(v->unit,"V");
    }
    strcpy(v->mode,c?"LAST":!r->events?"LAST":r->last_side==BELOW?"LOW":"HIGH");
    strcpy(v->tool.duration,num);
    if(unit[0]){strcat(v->tool.duration," ");strcat(v->tool.duration,unit);}
    strcpy(v->label[0],c?"BASE":"MIN");strcpy(v->label[1],"MAX");
    strcpy(v->field[0],"--");strcpy(v->field[1],"--");
    if(c){
        _Static_assert(sizeof("LIM 99.99Ω 10 kHz FIRST")<=sizeof v->tool.limits,"CONTACT limits");
        float trip=find?.8f*t->limit:contact_limit();
        unsigned value=(unsigned)(trip*100+.5f);
        unsigned places=value%100==0?0:value%10==0?1:2;
        strcpy(v->tool.limits,find?"AT ":"LIM ");
        char *end=fixed(v->tool.limits+(find?3:4),value/(places==2?1:places?10:100),places);
        strcpy(end,t->contact_slow?"Ω 1 kHz ":"Ω 10 kHz ");
        strcat(v->tool.limits,t->once?"FIRST":"ALL");
        if(find){
            strcpy(v->label[0],"MIN");strcpy(v->label[1],"LIMIT");
            if(r->have)ohms(v->field[0],r->base);
            ohms(v->field[1],t->limit);
        }else if(r->have){
            ohms(v->field[0],r->base);
            if(r->open)strcpy(v->field[1],"OPEN");
            else ohms(v->field[1],r->peak);
        }
    }else{
        char *p=fixed(v->tool.limits,t->low,2);
        strcpy(p," ~ ");
        p=fixed(p+3,t->high,2);
        strcpy(p,t->first?" V FIRST":" V ALL");
        if(r->have){
            voltagelabel(v->field[0],r->min);
            voltagelabel(v->field[1],r->max);
        }
    }
}
