/* Synchronous single-bin DFT. On 100 Hz .. 10 kHz the ADC has 200
 * samples/cycle. Both channels use the same settled window as stock().
 * Opposite samples cancel DC and even harmonics before float conversion.
 * Splitting the half period into quadrants gives 50 pairs of rotations. */
typedef struct {float ur,ui,ir,ii;} Fundamental;

static Fundamental fundamental200(const u16 *u,const u16 *i){
    static const float sin_q[51]={
        0.0000000000f,0.0314107591f,0.0627905195f,0.0941083133f,0.1253332336f,
        0.1564344650f,0.1873813146f,0.2181432414f,0.2486898872f,0.2789911060f,
        0.3090169944f,0.3387379202f,0.3681245527f,0.3971478906f,0.4257792916f,
        0.4539904997f,0.4817536741f,0.5090414158f,0.5358267950f,0.5620833779f,
        0.5877852523f,0.6129070537f,0.6374239897f,0.6613118653f,0.6845471059f,
        0.7071067812f,0.7289686274f,0.7501110696f,0.7705132428f,0.7901550124f,
        0.8090169944f,0.8270805743f,0.8443279255f,0.8607420270f,0.8763066800f,
        0.8910065242f,0.9048270525f,0.9177546257f,0.9297764859f,0.9408807690f,
        0.9510565163f,0.9602936857f,0.9685831611f,0.9759167619f,0.9822872507f,
        0.9876883406f,0.9921147013f,0.9955619646f,0.9980267284f,0.9995065604f,
        1.f
    };
    Fundamental a={0};
    u+=50;
    i+=50;
    for(unsigned k=0;k<50;k++){
        float c=sin_q[50-k],s=sin_q[k];
        float ux=u[k]-u[k+100],uy=u[k+50]-u[k+150];
        float ix=i[k]-i[k+100],iy=i[k+50]-i[k+150];
        a.ur+=ux*c-uy*s;
        a.ui-=ux*s+uy*c;
        a.ir+=ix*c-iy*s;
        a.ii-=ix*s+iy*c;
    }
    return a;
}

static int low_frequency_z(const u16 *u,const u16 *i,float *re,float *im){
    Fundamental a=fundamental200(u,i);
    float den=a.ir*a.ir+a.ii*a.ii;
    if(den<(100.f*32)*(100.f*32))return 0;
    float scale=(float)m.p.ref*m.p.gi/m.p.gu/den;
    *re=(a.ur*a.ir+a.ui*a.ii)*scale;
    *im=(a.ui*a.ir-a.ur*a.ii)*scale;
    return 1;
}

/* High resistance is a parallel model. Measure the signed current relative
 * to U, so a parasitic capacitance does not contribute to conductance.
 * Small current is normal here. Reject a collapsed voltage reference. */
static bool admittance(const u16 *u,const u16 *i,float *g,float *b){
    Fundamental a=fundamental200(u,i);
    float den=a.ur*a.ur+a.ui*a.ui;
    if(den<(100.f*128)*(100.f*128))return false;
    float scale=(float)m.p.gu/(m.p.ref*m.p.gi)/den;
    *g=(a.ir*a.ur+a.ii*a.ui)*scale;
    *b=(a.ii*a.ur-a.ir*a.ui)*scale;
    return isfinite(*g) && isfinite(*b);
}
