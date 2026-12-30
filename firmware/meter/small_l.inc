/* VL uses coherent I/Q at the selected excitation.
 * The application owns the contact and all transitions back to FN. */
static const MeterResult *vl_invalid(unsigned status,unsigned reason){
    fault(status);
    m.out.vl_reason=reason;
    return &m.out;
}

static void vl_gain(unsigned gain){
    m.p.gu=gain;
    m.skip=1;
    m.overload=0;
    reset_filter();
}

static const MeterResult *small_l_pair(const u16 *u,const u16 *i,
                                       Span su,Span si,uint32_t ms){
    float re,im;
    unsigned gain=m.fixed ? m.p.gu : VL_U;
    // The analog stages can compress before the ADC reaches either rail.
    // Reuse the FN gain-down window. USB raw IQ keeps the diagnostic pairs.
    if(clipped(si) || (!m.raw_iq && above_agc_window(si))){
        m.overload=0;
        return vl_invalid(M_LIMIT,VL_NORMAL);
    }
    if(!complex_pair(u,i,&re,&im)){
        // A collapsed drive or a distorted current is not proof of release.
        m.overload=0;
        bool driven=su.hi-su.lo>=1000;
        bool no_current=si.hi-si.lo<128;
        if(driven && no_current)return vl_invalid(M_OPEN,VL_NORMAL);
        return vl_invalid(M_BUSY,VL_WEAK);
    }
    if(clipped(su) || (!m.raw_iq && above_agc_window(su))){
        // A larger part may overload the voltage input before L is available.
        // Confirm on an unamplified window. Never display this probe.
        if(!m.fixed && m.p.gu==gain && ++m.overload>=3)vl_gain(1);
        return vl_invalid(M_LIMIT,VL_NORMAL);
    }
    m.overload=0;
    if(m.p.gu!=gain){
        // Conservative exit evidence, well above the 1 uH reactance (0.63 ohm).
        // High series resistance alone cannot prove that L is large.
        if(fabsf(im)>2.f)return vl_invalid(M_LIMIT,VL_RANGE);
        // Only return if the selected gain has enough headroom.
        if((su.hi-su.lo)*gain>3500)return vl_invalid(M_LIMIT,VL_NORMAL);
        vl_gain(gain);
        return vl_invalid(M_BUSY,VL_NORMAL);
    }
    if(!cal)return vl_invalid(M_BUSY,VL_NO_CAL);

    m.re+=re;
    m.im+=im;
    if(++m.count<VL_PAIRS)return NULL;

    re=m.re/VL_PAIRS;
    im=m.im/VL_PAIRS;
    reset_group();
    m.busy=0;
    if(m.settle){
        m.settle=0;
        return NULL;
    }
    float mag=length(re,im);
    if(mag>cal->z[5*m.p.level+m.p.fi][2])
        return vl_invalid(M_LIMIT,fabsf(im)>2.f ? VL_RANGE : VL_NORMAL);
    return convert(mag,atan2f(im,re),re,im,PATH_VL,ms);
}
