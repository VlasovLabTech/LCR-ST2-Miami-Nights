// T8. The marked frame is acquired in physical order J1 -> U -> I.
// Run once, at the end of I. All three arrays belong to this writer.
// No reuse of an earlier pair or history of contact, time or J1 slope.

// 40 samples of one period. Quadrature amplitude is ~18 times sine peak.
// Bound work also at 100 kHz. Express comparisons before PGA gain without
// a divide. A clipped sine must alternate between both rails coherently.
typedef struct {
    uint32_t tone,energy;
    int low,high;
} GuardAC;
static GuardAC trip_ac(const uint16_t *p){
    int lo=4095,hi=0,a=0,b=0,sum=0;
    uint32_t power=0;
    unsigned step=plan.fi==4 ? 1 : 5;
    p+=plan.fi==4 ? 200 : 50;
    for(unsigned q=0;q<4;q++){
        int part=0;
        for(unsigned j=0;j<10;j++,p+=step){
            int x=*p,z=x-2048;
            part+=z;
            power+=z*z;
            if(x<lo)lo=x;
            if(x>hi)hi=x;
        }
        sum+=part;
        if(!q)a=part;
        else if(q==1)b=part;
        else if(q==2)a-=part;
        else b-=part;
    }
    // Each signed difference is at most 40950. Avoid signed overflow
    // both when adding the squares and when removing the common mode.
    uint32_t tone=(uint32_t)(a*a)+(uint32_t)(b*b);
    return (GuardAC){tone,power-(uint32_t)((int64_t)sum*sum/40),lo,hi};
}

// One source of release evidence for 1X and the red advisory.
static bool opening_pair(const Frame *f){
    static const unsigned tenths[]={10,6,3,1};
    unsigned drive=tenths[plan.level];
    GuardAC i=trip_ac(f->data[1]);
    bool hf=plan.fi==4;
    uint64_t ceiling=18*(hf ? 2+2*drive : 2+(drive+4)/5)*plan.gi;
    // T8: +25% on the AC current amplitude only, across all profiles.
    // Compare 16 * measured power against 25 * the old squared limit.
    // Preserve fractional codes and reject equality and ADC saturation.
    if(i.low<=16 || i.high>=4079 || 16ull*i.tone>=25ull*ceiling*ceiling)return false;
    GuardAC u=trip_ac(f->data[0]);
    uint64_t lower=18*drive*(hf?90:130)*plan.gu;
    uint64_t upper=18*drive*(hf?150:210)*plan.gu;
    bool sine=u.low>16 && u.high<4079 && u.tone>14ull*u.energy &&
              u.tone>=lower*lower && u.tone<=upper*upper;
    bool clipped=plan.gu>1 && u.low<48 && u.high>4047 &&
                 u.tone>9ull*u.energy && u.tone>26000ul*26000;
    return sine || clipped;
}
