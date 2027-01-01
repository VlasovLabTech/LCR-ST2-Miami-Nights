/* No printf, heap, locale, or framebuffer. Format only when building a view. */
#include "app.h"
#include <math.h>
#include <string.h>

static const char *const modes[]={"AUTO","R","C","L","D","V"};
static const char *const name[]={"SPEED","START PAGE","ORIENTATION","BRIGHTNESS",
    "SLEEP","AUTO POWER","CALIBRATION","ABOUT","RESET","L METHOD",
    "SOUND","SPLASH","USB DATA","BATT CHECK","RESTART","SOUND MODE","MENU SFX","EXT VOLT GUARD"};
static const uint8_t icon[]={UI_SPEED,UI_START,UI_SIDE,UI_LIGHT,UI_SLEEP,UI_POWER,
    UI_CAL,UI_INFO,UI_RESET,UI_METHOD,UI_SOUND,UI_START,UI_USB,UI_POWER,UI_RESET,UI_SOUND,UI_SOUND,UI_POWER};
static const char *const si[]={"p","n","µ","m","","k","M","G"};
static const char *const units[]={"","Ω","F","H","V","V"};
static const float scale[]={1e-12f,1e-9f,1e-6f,.001f,1,1e3f,1e6f,1e9f};
static void set(char *p,unsigned n,const char *s){
    size_t len=strlen(s);
    if(len>=n){p[0]=0;return;}
    memcpy(p,s,len+1);
}
#define put(dst,s) set(dst,sizeof(dst),s)
static void add(char *p,unsigned n,const char *s){
    unsigned k=strlen(p);
    if(k+strlen(s)<n)memcpy(p+k,s,strlen(s)+1);
    else set(p,n,"--");
}
#define append(dst,s) add(dst,sizeof(dst),s)

/* At most 7 decimal digits plus sign and separator. */
static void digits(char *dst,uint32_t v,unsigned places,bool negative,bool trim){
    char rev[12];unsigned n=0;
    if(v && negative)*dst++='-';
    do{
        if(n==places && places)rev[n++]='.';
        rev[n++]='0'+v%10;v/=10;
    }while(v || n<=places);
    unsigned skip=0;
    if(trim && places){
        while(rev[skip]=='0')++skip;
        if(rev[skip]=='.')++skip;
    }
    while(n>skip)*dst++=rev[--n];
    *dst=0;
}
static void decimal(char *dst,float x,unsigned places,bool trim){
    static const unsigned mult[]={1,10,100,1000,10000};
    float scaled=fabsf(x)*mult[places];
    if(!(scaled<9999999)){set(dst,4,"OL");return;}
    digits(dst,(uint32_t)(scaled+.5f),places,x<0,trim);
}
static unsigned places(float v){
    v=fabsf(v);
    return v>=999.95f?0:v>=99.995f?1:v>=9.9995f?2:3;
}
typedef struct {char num[12],unit[8];} Quantity;
static Quantity quantity(float x,unsigned mode,bool trim){
    Quantity z={0};
    if(!isfinite(x) || mode>5){put(z.num,"--");return z;}
    if(mode==M_D){
        /* Vf comes from integer mV. Round half steps in integers, even
           when the binary float for e.g. 0.305 V is slightly off. */
        float scaled=fabsf(x)*1000;
        if(scaled>=9999999){put(z.num,"OL");return z;}
        unsigned mv=(unsigned)(scaled+.5f);
        unsigned decimals=mv<100?0:mv<300?3:2;
        digits(z.num,mv<300?mv:(mv+5)/10,decimals,x<0,false);
        put(z.unit,mv<100?"mV":"V");
        return z;
    }
    unsigned k=mode==M_C?0:mode==M_L?1:mode>=M_D?4:3;
    while(k<7 && fabsf(x)>=scale[k]*999.95f)++k;
    float y=x/scale[k];
    if(fabsf(y)>9999){put(z.num,"OL");return z;}
    unsigned d=places(y);
    if((mode==M_R && k==3) || (mode==M_L && k==1))d=1;
    if(mode==M_V)d=2;
    decimal(z.num,y,d,trim);
    put(z.unit,si[k]);append(z.unit,units[mode]);
    return z;
}
static void field(char *out,unsigned size,float value,unsigned mode,bool trim){
    Quantity z=quantity(value,mode,trim);
    set(out,size,z.num);
    if(z.unit[0]){add(out,size," ");add(out,size,z.unit);}
}
#define phys(dst,x,m) field(dst,sizeof(dst),x,m,false)
static void numeric(char *out,float v){
    if(!(fabsf(v)<9999.5f)){set(out,7,">9999");return;}
    decimal(out,v,places(v),false);
}
static const char *setting(unsigned s,unsigned choice){
    static const char *const speed[]={"FAST","ADAPTIVE","PRECISION"},
        *const start[]={"MAIN PAGE","LCR","SWEEP","SORTING","VOLTAGE"},
        *const grip[]={"AUTO","RIGHT","LEFT"},
        *const light[]={"10%","20%","30%","40%","50%","60%","70%","80%","90%","100%"},
        *const interval[]={"20 S","40 S","60 S"},
        *const sound_modes[]={"CONT ONLY","CONT+MUSIC","ALL ARCADE","ALL SOFT"};
    switch(s){
    case SPEED:return speed[choice];
    case START:return start[choice];
    case GRIP:return grip[choice];
    case LIGHT:return light[choice];
    case POWER:return power_times[choice].label;
    case SLEEP:return sleep_times[choice].label;
    case METHOD:return choice?"VLASOVLAB":"FNIRSI";
    case SOUND:return choice?light[choice-1]:"OFF";
    case PROFILE:
        // Keep the full-size SOUND MODE label in the two-column settings list.
        if(a.dialog!=EDIT){
            if(choice==AUDIO_MUSIC)return "CONT+MUS";
            if(choice==AUDIO_A)return "ARCADE";
            if(choice==AUDIO_B)return "SOFT";
        }
        return sound_modes[choice];
    case INTRO:case USB:case MENU_FX:case DC_GUARD:return choice?"ON":"OFF";
    case BATTERY:return interval[choice];
    case CAL:return a.source==3?"USER":a.source==2?"FACTORY":a.source==1?"WORKING":"NO CAL";
    default:return "";
    }
}
static void list(UiView *v){
    if(a.dialog==EDIT){
        v->page=a.setting==LIGHT?UI_BRIGHT:UI_CHOICE;
        v->count=options[a.setting];v->selected=a.choice;v->saved=*setting_ptr(a.setting);
        put(v->title,name[a.setting]);
    }else if(a.dialog==CAL_LIST){
        v->page=UI_CHOICE;v->count=CAL_ITEMS;v->selected=a.point;
        v->saved=a.source==1?CAL_WORK:a.source==2?CAL_RESERVE:255;
        put(v->title,"CALIBRATION");
    }else{
        v->page=UI_SETTINGS;v->count=SETTINGS_COUNT;v->selected=setting_index(a.setting);
    }
    unsigned first=ui_first(v->selected,v->count);
    for(unsigned i=0;i<5 && i+first<v->count;++i){
        unsigned j=i+first;
        UiItem *p=v->item+i;
        if(a.dialog==EDIT)put(p->name,setting(a.setting,j));
        else if(a.dialog==CAL_LIST)put(p->name,cal_names[j]);
        else {
            unsigned id=settings_order[j];
            p->icon=icon[id];put(p->name,name[id]);
            put(p->value,setting(id,*setting_ptr(id)));
        }
    }
}
static void buttons(UiView *v,const char *left,const char *right){
    put(v->dialog.button[0],left);put(v->dialog.button[1],right);v->selected=a.choice;
}
static void dialog(UiView *v){
    v->page=UI_DIALOG;
    char tmp[24];
    if(a.low>=3){
        v->battery=0;
        put(v->title,"POWER");put(v->dialog.line1,a.mv?"LOW BATTERY":"BATTERY ADC");
        if(a.mv){
            decimal(v->dialog.line2,a.mv*.001f,3,false);
            append(v->dialog.line2," V   ");
        }
        append(v->dialog.line2,"POWER OFF");return;
    }
    if(a.page==UI_DIALOG){
        put(v->title,"POWER");
        put(v->dialog.line1,a.charging?"CHARGING":"CHARGE DONE");
        put(v->dialog.line2,"EXTERNAL POWER");
        put(v->status,"PRESS POWER");
        return;
    }
    if(a.notice){
        put(v->title,"POWER");
        put(v->dialog.line1,a.notice==NOTICE_SLEEP?"SLEEP IN ":"POWER OFF IN ");
        digits(tmp,a.countdown,0,false,false);
        append(v->dialog.line1,tmp);
        append(v->dialog.line1," S");
        put(v->dialog.line2,"MOVE OR PRESS A KEY");
        return;
    }
    switch(a.dialog){
    case CONFIRM:
        put(v->title,name[a.setting]);
        put(v->dialog.line1,a.setting==RESET?"RESET SETTINGS?":"RESTART DEVICE?");
        if(a.setting==RESET)put(v->dialog.line2,"KEEP BOTH OEM TABLES");
        buttons(v,"CANCEL","CONFIRM");return;
    case SAVE_FAIL:
        put(v->title,"STORAGE");put(v->dialog.line1,"SAVE FAILED");
        put(v->dialog.line2,"CHANGES IN RAM ONLY");return;
    case CAL_PROMPT:
        put(v->title,"CALIBRATION");put(v->dialog.line1,cal_names[a.point]);
        put(v->dialog.line2,a.point>=CAL_WORK?"REPLACE USER COPY?":"CONNECT REFERENCE");
        buttons(v,"CANCEL","CONFIRM");return;
    case CAL_RUN:
        put(v->title,"CALIBRATION");put(v->dialog.line1,cal_names[a.point]);
        decimal(v->dialog.line2,a.cal_rows+1,0,false);
        append(v->dialog.line2,a.point==CAL_DC?"/1   ":"/20   ");
        decimal(tmp,a.cal_n,0,false);append(v->dialog.line2,tmp);
        append(v->dialog.line2,"/10  MENU CANCEL");return;
    case CAL_TX:case CAL_OK:case CAL_FAIL:
        put(v->title,"CALIBRATION");
        put(v->dialog.line1,a.dialog==CAL_TX?(link_host()?"CAL TX":"USB WAIT"):
            a.dialog==CAL_OK?"CALIBRATION OK":"CAL FAILED");
        put(v->dialog.line2,a.dialog==CAL_TX?"MENU TO STOP":"PRESS TO RETURN");return;
    case NOMINAL:{
        static const char *const steps[]={"FIRST DIGIT","SECOND DIGIT","THIRD DIGIT","DECADE"};
        put(v->title,"NOMINAL");phys(v->dialog.line1,nominal(cfg.sort-1),cfg.sort);
        put(v->dialog.line2,steps[a.sort_digit]);return;
    }
    case DUAL:{
        bool cap=a.live.x<0;
        put(v->title,"EQUIVALENT");
        if(!valid_result()){put(v->dialog.line1,"WAIT");return;}
        put(v->dialog.line1,"S  ");phys(tmp,a.live.rs,M_R);append(v->dialog.line1,tmp);
        append(v->dialog.line1,"  ");phys(tmp,cap?a.live.cs:a.live.ls,cap?M_C:M_L);
        append(v->dialog.line1,tmp);
        put(v->dialog.line2,"P  ");phys(tmp,a.live.rp,M_R);append(v->dialog.line2,tmp);
        append(v->dialog.line2,"  ");phys(tmp,cap?a.live.cp:a.live.lp,cap?M_C:M_L);
        append(v->dialog.line2,tmp);return;
    }
    case STATS:
        put(v->title,"STATISTICS");
        put(v->dialog.line1,"MIN  ");put(v->dialog.line2,"MAX  ");
        if(a.n){
            phys(tmp,a.min,a.stats_mode);append(v->dialog.line1,tmp);
            phys(tmp,a.max,a.stats_mode);append(v->dialog.line2,tmp);
        }else{append(v->dialog.line1,"--");append(v->dialog.line2,"--");}
        buttons(v,"CLEAR",app_mode()==M_D?"":a.zero?"ZERO OFF":"ZERO");
        return;
    default:return;
    }
}
static void sweep(UiView *v){
    unsigned mode=cfg.sweep;
    put(v->mode,modes[mode]);
    v->selected=a.row;
    put(v->sweep[0][0],mode==M_R?"Rs Ω":mode==M_C?"Cs F":"Ls H");
    put(v->sweep[0][1],mode==M_R?"Rp Ω":mode==M_C?"Cp F":"Lp H");
    put(v->sweep[0][2],mode==M_C?"D":"Q");
    for(unsigned r=0;r<5;r++){
        const MeterResult *p=a.rows+r;
        for(unsigned j=0;j<3;j++){
            char *out=v->sweep[1+r][j];
            if(!a.row_ready[r] || p->status!=M_OK){set(out,12,"--");continue;}
            if((j==2 && (mode==M_C ? !p->x : !p->rs)) ||
               (j==1 && mode==M_R && !p->rs)){set(out,12,"--");continue;}
            if(j==2){numeric(out,mode==M_C?p->d:p->q);continue;}
            float x=mode==M_R?(j?p->rp:p->rs):mode==M_C?(j?p->cp:p->cs):(j?p->lp:p->ls);
            Quantity q=quantity(x,mode,true);
            set(out,12,q.num);
            if(q.unit[0] && strcmp(q.unit,units[mode])){
                q.unit[strlen(q.unit)-strlen(units[mode])]=0;
                add(out,12,q.unit);
            }
        }
    }
}
static void diode(UiView *v){
    const MeterResult *p=&a.live;
    put(v->label[0],"IF");
    if(!valid_result())return;
    /* Keep a low IF readable in both phases. HOLD retains a steady color. */
    v->if_alert=p->status==M_OK && (p->flags&M_LOW) && !p->projected &&
                p->if_shortfall && p->ifwd>0 &&
                (v->held || ticks%1000u<600u);
    if(p->status==M_ADJ){
        put(v->status,"");
        put(v->field[0],"WAIT");
        return;
    }
    put(v->status,p->projected?"EST":
        (p->flags&M_LOW)?"LOW":p->flags&M_SBD?"SBD":"");
    if(fabsf(p->ifwd-.001f)<.5e-6f)put(v->field[0],"1 mA");
    else if(p->ifwd>0){
        bool recovered=p->status==M_MEM;
        if(recovered)v->field[0][0]='~';
        decimal(v->field[0]+recovered,p->ifwd*1e6f,0,false);
        append(v->field[0],recovered?"µA":" µA");
    }
    /* IR and VR are one measurement. Omit the pair rather than clipping
       an out-of-range value to three digits or reporting a spurious zero. */
    if(p->projected){
        put(v->field[1],"EST 1 mA");
        return;
    }
    float ir=p->irev*1e6f, vr=p->vrev*1000.f;
    if(ir>=.5f && ir<999.5f && vr>=.5f && vr<9999.5f){
        put(v->label[1],"IR");
        v->field[1][0]='~';
        decimal(v->field[1]+1,ir,0,false);append(v->field[1],"µA");
        decimal(v->vr,vr,0,false);append(v->vr,"mV");
    }
}
static void sorting(UiView *v){
    static const char *const tol[]={"0.5%","1%","2%","5%","10%"};
    v->focus=a.focus?a.focus-1:3;
    v->sort.total=a.total;v->sort.pass=a.pass;
    put(v->label[0],"NOM");put(v->label[1],"TOL");
    float ref=nominal(cfg.sort-1);
    field(v->field[0],sizeof v->field[0],ref,cfg.sort,true);
    put(v->field[1],tol[cfg.tolerance]);
    if(valid_result()){
        float diff=(app_value()/ref-1)*100;
        v->sort.ok=a.sort.decided ? a.sort.passed : SORT_PENDING;
        char tmp[12];
        if(diff>0)put(v->sort.deviation,"+");
        decimal(tmp,diff,2,false);append(v->sort.deviation,tmp);
        append(v->sort.deviation,"%");
    }
}
static void lcr(UiView *v,Tune t){
    static const char *const left[]={"R","C","L","Z"},*const right[]={"X","D","Q","θ"};
    const MeterResult *p=&a.live;
    if(p->mode>=1 && p->mode<=3 && valid_result())v->part=modes[p->mode][0];
    else if(a.mode)v->part=modes[a.mode][0];
    put(v->label[0],left[t.left]);put(v->label[1],right[t.right]);
    if(!valid_result())return;
    switch(t.left){
    case 0:phys(v->field[0],p->r,M_R);break;
    case 1:if(p->x<0)phys(v->field[0],p->c,M_C);break;
    case 2:if(p->x>0)phys(v->field[0],p->l,M_L);break;
    case 3:phys(v->field[0],p->z,M_R);break;
    }
    switch(t.right){
    case 0:phys(v->field[1],p->x,M_R);break;
    case 1:if(p->x!=0)numeric(v->field[1],p->d);break;
    case 2:if(p->r!=0)numeric(v->field[1],p->q);break;
    case 3:decimal(v->field[1],p->theta,1,false);append(v->field[1],"°");break;
    }
}
static void millivolts(UiView *v,unsigned i,bool valid,int mv){
    memset(v->field[i],0,sizeof v->field[i]);
    if(!valid){put(v->field[i],"--");return;}
    v->field[i][0]=mv<0?'-':'+';
    digits(v->field[i]+1,mv<0?-mv:mv,0,false,false);
    append(v->field[i]," mV");
}
void app_view(UiView *v){
    memset(v,0,sizeof *v);
    v->right=a.right;v->held=a.held;v->focus=a.focus;
    v->charging=a.charging;v->usb=link_host();v->external=a.external;
    v->battery=a.mv<=3500?0:a.mv>=4200?100:(a.mv-3500)/7;
    // PA0 may follow the supply on USB. Use the OEM charge-status pins
    // instead of interpreting that voltage as a full cell.
    if(a.external)v->battery=a.charging?255:100;
    v->page=a.page;
    if(a.low>=3){dialog(v);return;}
    if(panel_off()){v->page=UI_OFF;return;}
    if(hal_guard_status()){
        v->page=UI_DIALOG;
        v->dialog.danger=1;
        put(v->title,"EXT VOLT");
        put(v->dialog.line1,hal_guard_status()==DC_TRIP?"EXT VOLTAGE":"REF ERROR");
        put(v->dialog.line2,"DISCONNECT TIPS");
        put(v->status,"MENU: EXIT");
        const GuardTrace *trace=hal_guard_trace();
        if(trace){
            int32_t delta=trace->ac_peak16 ? trace->ac_peak16 : trace->delta;
            unsigned scale=52u*(trace->ac_peak16 ? 1u : trace->fi==4 ? 40u : 200u);
            unsigned mv=((unsigned)(delta<0 ? -delta : delta)*55+scale/2)/scale;
            put(v->field[0],trace->ac_peak16?"AC ":trace->mv==DC_ABSOLUTE_MV?"ABS ":"1X ");
            append(v->field[0],delta<0?"-":"+");
            digits(v->field[0]+strlen(v->field[0]),mv,0,false,false);
            append(v->field[0],"mV");
            put(v->field[1],"LIM ");
            digits(v->field[1]+4,trace->mv,0,false,false);
            append(v->field[1],"mV");
        }
        return;
    }
    if(a.page==UI_DIALOG || a.notice){dialog(v);return;}
    if(a.save_warning){
        v->page=UI_DIALOG;
        put(v->title,"STORAGE");
        put(v->dialog.line1,"SAVE FAILED");
        put(v->dialog.line2,"CHANGES IN RAM ONLY");
        return;
    }
    if(a.dialog==TOOL_LIST || a.dialog==TOOL_EDIT){tool_view(v);return;}
    if(a.page==UI_SCOPE){wave_view(v);return;}
    if(a.page==UI_TREND && !a.dialog){trend_view(v);return;}
    if(tool_page() || a.page==UI_TREND){tool_view(v);return;}
    if(a.dialog==INFO){v->page=UI_ABOUT;return;}
    if(a.dialog==EDIT || a.dialog==CAL_LIST || (a.page==UI_SETTINGS && !a.dialog)){
        list(v);return;
    }
    if(a.dialog){dialog(v);return;}
    if(a.page==UI_HOME){v->selected=a.home;return;}
    if(!reading())return;
    Tune t=app_tune();v->freq=t.fi;v->level=t.level;
    if(a.page==UI_VOLT){
        v->freq=voltage_raw();
        v->level=cfg.v_pref>>1;
    }
    if(a.page==UI_SWEEP){sweep(v);return;}
    unsigned mode=app_mode();
    v->hyb=a.page==UI_LCR && mode==M_L && a.vl.active &&
           t.fi==VL_FI && t.level==VL_LEVEL &&
           !(a.remote.token && a.remote.kind==REMOTE_IQ);
    put(v->mode,modes[mode]);
    if(mode==M_D)v->page=UI_DIODE;
    if(valid_result()){
        v->subdued=a.page==UI_LCR && mode>=M_R && mode<=M_L && a.subdued;
        float x=app_value();
        /* On the ST2 the pulse detector's side bit is opposite to the
           diode drawing's reference direction. Keep the USB bit raw. */
        if(mode==M_V)v->reversed=x<0;
        else if(mode==M_D)v->reversed=a.live.mode==M_D && !a.live.reverse;
        else v->reversed=a.live.reverse;
        Quantity q=quantity(mode==M_V?fabsf(x):x,a.live.mode,false);
        put(v->value,q.num);put(v->unit,q.unit);
        if(mode==M_D && (a.live.flags&M_CONT)){
            v->part='R';
            put(v->status,"CONT");
            return; // No diode currents in continuity mode.
        }
        if(!a.source)put(v->status,"NO CAL");
        else if(a.zero)put(v->status,"ZERO");
        else if(a.page==UI_VOLT && voltage_raw())put(v->status,"RAW");
        if(a.live.mode==M_L && a.page==UI_LCR){
            if(v->status[0])append(v->status," ");
            append(v->status,a.live.flags&M_IQ?"IQ":a.live.flags&M_HYB?"VL":"FN");
        }
        if(mode==M_R && a.page==UI_LCR && (a.live.flags&M_EST)){
            if(v->status[0])append(v->status," ");
            append(v->status,"H1");
        }
    }else{
        if(a.live.status==M_OPEN)put(v->value,mode==M_D?"NO D":"OPEN");
        else if(a.live.status==M_LIMIT)put(v->value,"OL");
        else put(v->value,"WAIT");
        if(a.vl.active){
            if(a.live.vl_reason==VL_NO_CAL)put(v->status,"VL NO CAL");
            else if(a.live.vl_reason==VL_WEAK)put(v->status,"WEAK");
            else put(v->status,a.remote.token && a.remote.kind==REMOTE_IQ?"IQ":"VL");
        }
    }
    if(a.remote.token){
        char tag[sizeof v->status];
        put(tag,"AI");
        if(v->status[0]){append(tag," ");append(tag,v->status);}
        put(v->status,tag);
    }
    put(v->field[0],"--");
    if(mode==M_D){diode(v);return;}
    put(v->field[1],"--");
    if(mode==M_V){
        put(v->label[0],"MAX");put(v->label[1],"MIN");
        if(a.n){phys(v->field[0],a.max,M_V);phys(v->field[1],a.min,M_V);}
    }else if(a.page==UI_SORT)sorting(v);
    else {
        lcr(v,t);
        int mv=v->held ? a.held_dc_mv : hal_guard_warning();
        if(cfg.dc_guard && a.page==UI_LCR && mode<=M_L){
            v->dc_warn=mv!=0;
            if(mv){
                bool ac=v->held ? a.held_ac : hal_guard_ac();
                put(v->label[1],ac?"RMS":"DC");
                millivolts(v,1,true,mv);
                if(ac && v->field[1][0]=='+')
                    memmove(v->field[1],v->field[1]+1,strlen(v->field[1]));
            }
        }
    }
}
