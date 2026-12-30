#include "app.h"
#include <math.h>

enum { STABLE_MS=250, OPEN_MS=120 };

void sort_gap(void){
    // A data gap cannot count as a release or as a stable new part.
    a.sort.opening=false;
    a.sort.settling=false;
}

/* Return true to keep the already published decision. Count, tone, display
 * and USB all refer to the same snapshot until a confirmed open circuit. */
bool sort_consume(const MeterResult *v,uint32_t now){
    SortSession *run=&a.sort;
    if(v->status==M_OPEN){
        run->settling=false;
        if(!run->decided)return false;
        if(!run->opening){
            run->since=now;
            run->opening=true;
        }
        if(!elapsed(now,run->since,OPEN_MS))return true;
        *run=(SortSession){0};
        a.n=0;
        return false;
    }

    run->opening=false;
    if(v->status!=M_OK || !isfinite(v->value)){
        run->settling=false;
        return false;
    }
    if(run->decided){
        if(a.live.status!=M_OK)++a.seq;
        a.live=run->accepted;
        return true;
    }
    if(a.dialog==NOMINAL){
        run->settling=false;
        return false;
    }
    float percent=fabsf(v->value/stored_nominal(cfg.sort-1)-1.f)*100.f;
    bool inside=percent<=tolerance();
    if(!run->settling || (v->flags&M_NEW) || run->passed!=inside){
        run->settling=true;
        run->passed=inside;
        run->since=now;
        return false;
    }
    if(!elapsed(now,run->since,STABLE_MS))return false;

    run->accepted=*v;
    run->decided=true;
    if(a.total<UINT32_MAX){
        ++a.total;
        if(run->passed)++a.pass;
    }
    sound_play(run->passed ? FX_PASS : FX_FAIL);
    return false;
}
