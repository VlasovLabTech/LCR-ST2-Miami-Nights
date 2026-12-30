/* Synthetic samples in the same SI units as the firmware. No device I/O. */
const examples={L:'82 nH inductor',R:'47 Ω resistor',C:'100 nF capacitor',D:'1N4148 diode',
  V:'Voltage · TREND',SWEEP:'Frequency sweep · SWEEP',SORTING:'Sorting · 47 Ω',WATCH:'Monitor · WATCH',
  TIMER:'Timing · TIMER',CONTACT:'Contact · CONTACT'};
function example(which,i) {
  const page=which==='V'?'TREND':which.length===1?'LCR':which;
  const mode=({TREND:'V',WATCH:'V',TIMER:'V',CONTACT:'R',SORTING:'R',SWEEP:'L'})[page]||which;
  const t=i/10, dc=mode==='V', diode=mode==='D', sweep=page==='SWEEP';
  const sin=Math.sin;
  const noise=k=>{const x=sin(21.7231*(k+1))*17326.837; return x-Math.floor(x)-0.5;};
  const ripple=k=>noise(k)*0.7+noise(k+8)*0.4+noise(k+3)*0.54;
  const pulse=(p,width,period)=>Math.exp(-(((t%period-p)/width)**2));
  const wave=0.27*sin(t*0.52)+0.16*sin(t*1.35)+0.09*sin(t*2.9)+0.055*sin(t*5.7)+
    0.6*pulse(13,1.8,30)-0.48*pulse(23,1.2,30)+0.21*ripple(i);
  const drift=0.25*sin(t*0.62+2)+0.17*sin(t*1.66)+0.07*sin(t*3.19)-0.45*pulse(8,1.1,21)+
    0.64*pulse(17.5,1.3,25)+0.21*ripple(i+1234);
  const hz=dc?null:sweep?ST2.frequencies[i%5]:mode==='L'?100000:1000;
  const lev=dc?null:diode?1:0.6;
  const row={seq:i+1,ms:10000+i*100,count:i+1,page,mode,detected:mode,status:'OK',unit:ST2.units[ST2.modes.indexOf(mode)],
    speed:sweep?'Fast':'Adaptive',method:'VlasovLab',calibration:'working',frequency_Hz:hz,level_V:lev,
    hold:0,zero:0,external:1,charging:0,tips_right:0,screen_off:0,usb_host:1,sleep:0,
    battery_mV:4070,flags:'',algorithm:'',time_local:localISO(new Date(demoEpoch+100*i))};
  if (dc) {
    row.value=3.302+wave*0.03-0.44*pulse(8,0.42,14);
    if(page==='TIMER') row.value=1.81+1.79*sin(t*1.1);
    row.raw_V=row.value+0.009*noise(i);
    row.reverse=0;
    if(page==='TREND') Object.assign(row,{trace:'MIN/MAX',trend_s:60,y_scale:'AUTO',watch:'OFF'});
  } else if (diode) {
    Object.assign(row,{value:Math.round(595+wave*7)/1000,IF_A:0.001,IR_A:(1.6+drift)*1e-6,VR_V:0.91,flags:'EST',reverse:0});
  } else {
    let r=0.1712+0.0015*drift, x=0;
    if(mode==='L') {
      row.value=sweep?(10+wave*0.02-i%5*0.015)*1e-6:(82.36+wave*0.54)*1e-9;
      x=2*Math.PI*hz*row.value;
      row.algorithm=sweep?'FN':'HYB';row.flags=sweep?'':'HYB|VL_ACTIVE';
    } else if (mode==='C') {
      row.value=(99.84+wave*0.38)*1e-9;
      x=-1/(2*Math.PI*hz*row.value);r=1.82+drift*0.1;
    } else {
      r=row.value=47.12+wave*0.065; x=0.03+drift*0.012;
      if (page==='SORTING') {
        const part=Math.floor(i/24), pending=i%24<3;
        row.count=part+Number(!pending);
        row.nominal=47;row.tolerance_pct=1;
        r=row.value=47.12+0.7*sin((part+1)*1.5);
        row.flags=pending?'SORT_WAIT':Math.abs(r/47-1)<=.01?'SORT_PASS':'SORT_FAIL';
      }
      if(page==='CONTACT') r=row.value=0.38+drift*0.02;
    }
    Object.assign(row,{R_ohm:r,X_ohm:x,Z_ohm:Math.hypot(r,x)});
    if (page!=='SORTING' && page!=='CONTACT') {row.D=r/Math.abs(x);row.Q=Math.abs(x)/r;}
  }
  if(['WATCH','TIMER','CONTACT'].includes(page)) {
    const timer=page==='TIMER', contact=page==='CONTACT';
    const events=timer?Math.floor(t*1.1/(2*Math.PI)):Math.floor((t+6.25)/14);
    const active=contact?t%14>=7.8 && t%14<8.2:row.raw_V<3;
    Object.assign(row,{events,count:events,phase:timer?'SEEK':active?'ACTIVE':'ARMED',
      event_type:events?(timer?'RISE':contact?'BREAK':'LOW'):'',event_ms:events?(timer?1550:400):null});
    if (contact) {
      row.open_seen=+(events>0); row.minimum=0.379; row.maximum=0.41;
      if(active) {row.status='OPEN';row.R_ohm=row.Z_ohm=row.X_ohm=row.value=null;}
    }
  }
  Object.assign(row,{diag_ms:row.ms,accel_addr:'0x19',accel_valid:1,accel_x:13+i%2,accel_y:-123,accel_z:997,
    missed:0,range_retries:0,lcd_errors:0});
  if(!dc) Object.assign(row,{adc_ms:row.ms,range_ohm:100,gain_U:32,gain_I:1,U_min:513,U_max:3618,
    I_min:920,I_max:3194,adc_Hz:hz,adc_level_V:lev,adc_mode:mode,clip_U:0,clip_I:0});
  return row;
}
