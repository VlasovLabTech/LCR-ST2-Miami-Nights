/* Fallback for an unbracketed full-drive contact only. Use unrounded ADC
 * pairs, never an old result, trimmed Vf, feedback point or an SBD plateau.
 * One vote per 25 uA bin. Bounding the medians to the last five samples
 * keeps both storage and execution time independent of the contact length. */
enum { VF_FIRST=100, VF_STEP=25, VF_BINS=36, VF_N=5 };
/* 1% allowance below 500 uA. Compare the same rounded uA shown on LCD. */
enum { VF_MIN_PEAK_UA=495 };
typedef struct { u16 i[VF_N],j[VF_N]; uint8_t n,pos; } VfBin;
static struct { VfBin bin[VF_BINS]; unsigned peak,count; } vf;

static void vf_reset(void){
    if(vf.count)memset(&vf,0,sizeof vf);
}
__attribute__((noinline))
static void vf_append(unsigned i,unsigned j){
    unsigned ua=i*275u/273u;
    if(ua<VF_FIRST || ua>=1000){vf_reset();return;}
    VfBin *b=&vf.bin[(ua-VF_FIRST)/VF_STEP];
    if(!b->n)++vf.count;
    if(b->n<VF_N)++b->n;
    b->i[b->pos]=i;b->j[b->pos]=j;
    if(++b->pos==VF_N)b->pos=0;
    unsigned shown=(i*275u+136u)/273u;
    if(shown>vf.peak)vf.peak=shown;
}
static float vf_median(const u16 *v,unsigned n){
    u16 a[VF_N];
    for(unsigned k=0;k<n;k++){
        unsigned p=k;
        while(p && a[p-1]>v[k]){a[p]=a[p-1];--p;}
        a[p]=v[k];
    }
    return .5f*(a[n/2]+a[(n-1)/2]);
}
/* ln(IF/1mA). Normalize to 0.5..1 first, then |x| <= 1/3.
 * No libm logarithms and no table. The first omitted term is 2*x^9/9. */
static float vf_log(float code){
    float z=code*(275.f/273000.f),shift=0;
    while(z<.5f){z*=2.f;shift-=.69314718f;}
    float x=(z-1.f)/(z+1.f),xx=x*x;
    return shift+2.f*x*(1.f+xx*(1.f/3.f+xx*(1.f/5.f+xx*(1.f/7.f))));
}
/* Centered least squares. Reject a flat current, poor fit, reversed
 * slope or an estimate outside the diode measurement range. */
__attribute__((noinline))
static unsigned vf_fit(void){
    if(vf.count<3)return 0;
    float x[VF_BINS],y[VF_BINS],sx=0,sy=0;
    unsigned n=0;
    for(unsigned k=0;k<VF_BINS;k++){
        const VfBin *b=&vf.bin[k];
        if(!b->n)continue;
        x[n]=vf_log(vf_median(b->i,b->n));
        y[n]=vf_median(b->j,b->n)*1.0577f;
        sx+=x[n];sy+=y[n];++n;
    }
    if(x[n-1]-x[0]<.09531f)return 0; /* ln(1.10) */
    float mx=sx/n,my=sy/n,xx=0,xy=0;
    for(unsigned k=0;k<n;k++){
        float u=x[k]-mx;
        xx+=u*u;xy+=u*(y[k]-my);
    }
    float slope=xy/xx,mv=my-slope*mx;
    if(!(slope>0 && mv>=y[n-1] && mv<=1740.f && mv-y[n-1]<=120.f))return 0;
    float err=0;
    for(unsigned k=0;k<n;k++){
        float delta=y[k]-(mv+slope*x[k]);
        if(fabsf(delta)>8.f)return 0;
        err+=delta*delta;
    }
    return err<=16.f*n ? (unsigned)(mv+.5f) : 0;
}
