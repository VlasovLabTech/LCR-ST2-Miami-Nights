/* VlasovLab ST2B v1. Keep the public field names in sync with the firmware report. */
const ST2 = (() => {
  const list = s => s.split(' ');
  const modes = list('AUTO R C L D V');
  const pages = list('OFF BOOT HOME LCR D VOLTAGE SWEEP SORTING SETTINGS CHOICE BRIGHT ABOUT DIALOG WATCH TIMER CONTACT TREND RESERVED SCOPE');
  const divUs=[10,20,50,100,200,500,1000,2000,5000,10000,20000,50000,100000,200000];
  const gains=[1,2,4,8,16,32];
  const profile=(div,gain,trigger)=>Number.isInteger(div) && div>=0 && div<divUs.length && gains.includes(gain) && [0,1,2].includes(trigger);
  const statuses = list('BUSY OK OPEN LIMIT ADJ MEM');
  const phases = list('READY SEEK ARMED ACTIVE DONE STOP');
  const flags = list('EST SBD LOW CONT BEEP HYB FALLBACK SMOOTH PARALLEL NEW IQ SORT_WAIT SORT_PASS SORT_FAIL VL_ACTIVE STALE');
  const speeds = list('Fast Adaptive Precision'), methods = list('FNIRSI VlasovLab');
  const cal = list('nominal working factory user'), units = ['', 'ohm', 'F', 'H', 'V', 'V'];
  const frequencies = [100,120,1000,10000,100000], levels = [1,0.6,0.3,0.1];
  const bits = list('hold zero external charging tips_right screen_off usb_host sleep');
  const baseKeys = list('time_local fresh seq ms count page mode detected status value unit minimum maximum frequency_Hz level_V speed method calibration hold zero external charging tips_right screen_off usb_host sleep reverse battery_mV flags R_ohm X_ohm Z_ohm D Q algorithm phase events event_ms single_step open_seen event_type raw_V trend_s trace y_scale watch cursor_ms trigger_age_ms IF_A IR_A VR_V nominal tolerance_pct');
  const diagKeys = list('diag_ms adc_ms range_ohm gain_U gain_I U_min U_max I_min I_max adc_Hz adc_level_V adc_mode clip_U clip_I accel_addr accel_valid accel_x accel_y accel_z missed range_retries lcd_errors');
  const scopeKeys=list('v_filter_off scope_Hz scope_gain scope_trigger scope_div scope_flags');
  const keys = [...baseKeys, ...diagKeys, ...scopeKeys];
  function view(input, sizes) {
    let v = input instanceof DataView ? input : ArrayBuffer.isView(input) ?
      new DataView(input.buffer,input.byteOffset,input.byteLength) : new DataView(input);
    if (sizes.includes(v.byteLength-1) && v.getUint8(0)===0)
      v = new DataView(v.buffer,v.byteOffset+1,v.byteLength-1);
    if (!sizes.includes(v.byteLength)) throw Error(tr('Unsupported packet size of ') + v.byteLength + tr(' bytes.'));
    return v;
  }
  function valid(condition, msg=tr('Invalid ST2B field')) { if (!condition) throw Error(msg); }
  const get = (v,show=true) => show && Number.isFinite(v) ? v : null;
  function decode(input) {
    const v = view(input,[64]);
    const b = i=>v.getUint8(i), u=i=>v.getUint32(i,true), w=i=>v.getUint16(i,true);
    valid(u(0)===0x42325453,tr('Expected an ST2B report'));
    const page=b(16), sel=b(17), k=b(18), status=b(19), fi=b(20), level=b(21);
    const speed=b(22), method=b(23), state=b(24), f=w(26), unit=b(30), source=b(31);
    valid(page<pages.length && page!==17 && sel<6 && k<6 && status<6 && (fi<5 || fi===255) &&
      (level<4 || level===255) && speed<3 && method<2 && unit<6 && source<4);
    const [value,lo,hi,r,x,z,d,q] = Array.from({length:8},(_,i)=>v.getFloat32(32+4*i,true));
    const ok = [1,4,5].includes(status), ac=ok && k>=1 && k<=3, diode=(status===1||status===5)&&k===4;
    const tool=page>=13 && page<=15, trend=page===16;
    // LIVE occupies bit 5 only. Keep the existing trace/axis/watch combinations.
    if (trend) valid(Number.isInteger(z) && ((z>=0 && z<=21) || (z>=32 && z<=52 && !(z&1))) && (z&6)!==6 &&
      [2000,10000,60000,300000].includes(x),tr('Invalid TREND parameters'));
    if (tool) valid(Number.isInteger(q) && q>=0 && q<64 && q%8<phases.length,tr('Invalid event state'));
    const code=tool?q:0, edge=(code>>3)&3;
    const step=page===14 && u(12)>0 && d===0 && code%8!==3;
    const row = {
      seq:u(4),ms:u(8),count:u(12),page:pages[page],mode:modes[sel],detected:modes[k],
      status:statuses[status],value:get(value,ok),unit:units[unit],minimum:get(lo),maximum:get(hi),
      frequency_Hz:frequencies[fi]??null,level_V:levels[level]??null,speed:speeds[speed],
      method:methods[method],calibration:cal[source],reverse:ok && k>=4?b(25):null,battery_mV:w(28),
      flags:flags.filter((_,i)=>f&(1<<i)).join('|'),R_ohm:get(r,ac),X_ohm:get(x,ac),
      Z_ohm:get(z,ac),D:get(d,ac&&page!==7&&!tool&&x!==0),Q:get(q,ac&&page!==7&&!tool&&r!==0),
      algorithm:ok && k===3?(f&32?'HYB':f&1024?'IQ':'FN'):'',
      phase:tool?phases[code%8]:'',events:tool?u(12):null,event_ms:get(d,tool&&!step),
      single_step:page===14?+step:null,open_seen:page===15?(code>>5)&1:null,
      event_type:page===15 && edge===1?'RETURN':(page===14?['','FALL','RISE','']:['','LOW','HIGH','BREAK'])[edge],
      raw_V:get(r,ok&&(trend||(tool&&page!==15))),trend_s:trend?x/1000:null,
      trace:trend?(z&32?'LIVE':['MIN/MAX','AVG'][z&1]):'',y_scale:trend?['AUTO','FIXED','REL'][(z>>1)&3]:'',
      watch:trend?['OFF','LINES','AUTO HOLD'][(z>>3)&3]:'',cursor_ms:get(d,trend),
      trigger_age_ms:get(q,trend),IF_A:get(r,diode&&r>0),IR_A:get(x,diode&&x>0),
      VR_V:get(z,diode&&z>0),nominal:get(d,page===7),tolerance_pct:get(q,page===7)
    };
    bits.forEach((key,i)=>row[key]=(state>>i)&1);
    if(page===5 && x===-1)row.v_filter_off=1;
    if(page===18){
      valid(sel===5 && k===5 && unit===5 && fi===255 && level===255 && [0,1,3].includes(status) &&
        profile(d,x,z) && [0,1,2,3].includes(q) && Math.abs(r-4e7/divUs[d])<1);
      Object.assign(row,{scope_Hz:r,scope_gain:x,scope_trigger:z,scope_div:d,scope_flags:q});
    }
    // DC Guard firmware reuses five otherwise invalid impedance slots.
    // Keep the diagnostic separate from valid readings.
    if(isGuard(row,r,x,z,d,q)) Object.assign(row,{guard_mV:-r,guard_ref:x,guard_a:z,guard_b:d,guard_c:q});
    return row;
  }

  function isGuard(row,tag,ref,a,b,c) {
    return row.page==='LCR' && row.hold===1 && row.status==='LIMIT' &&
      [-100,-200,-400,-500,-525,-575,-600,-675,-700,-800,-850,-1000,-1200,-1700,-2500].includes(tag) && ref>=1024 && ref<=3072 && [a,b,c].every(Number.isFinite);
  }
  const guardFields=['guard_mV','guard_ref','guard_a','guard_b','guard_c'];

  function diagnostics(input) {
    const v=view(input,[8,48]);
    const u=i=>v.getUint32(i,true),w=i=>v.getUint16(i,true),b=i=>v.getUint8(i),s=i=>v.getInt16(i,true);
    valid(u(0)===0x42325453 && u(4)===0x01474f4c,tr('Unknown ST2BLOG response'));
    if (v.byteLength===8) return {};
    const ref=w(16), addr=b(38), motion=b(39);
    valid(!ref || (b(28)<5 && b(29)<4 && b(30)<6),tr('Invalid ADC window'));
    const out={diag_ms:u(8),accel_addr:addr?'0x'+addr.toString(16):'',accel_valid:motion,
      accel_x:motion?s(32):null,accel_y:motion?s(34):null,accel_z:motion?s(36):null,
      missed:u(40),range_retries:u(44),lcd_errors:b(31)&128?(b(31)>>2)&31:null};
    if (ref) Object.assign(out,{adc_ms:u(12),range_ohm:ref,gain_U:b(18),gain_I:b(19),
      U_min:w(20),U_max:w(22),I_min:w(24),I_max:w(26),adc_Hz:frequencies[b(28)],
      adc_level_V:levels[b(29)],adc_mode:modes[b(30)],clip_U:b(31)&1,clip_I:(b(31)>>1)&1});
    return out;
  }

  function isFresh(r,prev) {
    return +(r.status==='OK' && !r.hold &&
      (!prev || ['seq','mode','frequency_Hz','level_V','page'].some(k=>r[k]!==prev[k])));
  }
  function crc32(bytes) {
    let c=0xffffffff;
    for (const byte of bytes) {
      c^=byte;
      for(let j=0;j<8;j++) c=(c>>>1)^((c&1)?0xedb88320:0);
    }
    return (~c)>>>0;
  }
  // Require two complete
  // adjacent rounds with identical payloads AND per-table RAM comparisons.
  class Calibration {
    constructor() {this.errors=0; this.done=null; this.reset();}
    reset() {this.first=null; this.frames=[];}
    get progress() {return this.done?76:this.frames.length+(this.first?38:0);}
    push(input) {
      if (this.done) return;
      const v=view(input,[64]), a=new Uint8Array(v.buffer,v.byteOffset,64);
      const round=a[4], slot=a[5], index=a[6];
      if (!isCal(v) || round>=6 || slot>=2 || index>=19 || a[7]>1 ||
          (index===18 && a.subarray(40,60).some(Boolean)) ||
          crc32(a.subarray(0,60))!==v.getUint32(60,true)) {
        this.errors++; this.reset(); return;
      }
      const n=19*slot+index;
      if (n!==this.frames.length || (n && this.frames[0][4]!==round)) {
        if(this.progress) this.errors++;
        this.reset();
        if(n) return;
      }
      this.frames.push(a.slice());
      if (this.frames.length!==38) return;
      const pair={round,tables:[new Uint8Array(968),new Uint8Array(968)],matches:[true,true]};
      this.frames.forEach((r,i)=>{
        const id=r[5], at=(i%19)*52;
        pair.tables[id].set(r.subarray(8,8+Math.min(52,968-at)),at);
        if (r[7]) pair.matches[id]=false;
      });
      this.frames=[];
      const prev=this.first;
      if (prev && (prev.round+1)%6===round && pair.tables.every((t,id)=>
        pair.matches[id]===prev.matches[id] && t.every((b,i)=>b===prev.tables[id][i]))) {
        this.done=pair;
        return pair;
      }
      if (prev) this.errors++;
      this.first=pair;
    }
  }
  const isCal = v=>v.getUint32(0,true)===0x064c4143;
  const isMeter = d=>['LCR-ST2 Miami Nights','VlasovLab ST2'].includes(d.productName) &&
    d.collections?.some(c=>c.usagePage===0xff63 && c.usage===2);
  const isScope=v=>v.getUint32(0,true)===0x31504353;
  return {divUs,gains,profile,scopeKeys,isGuard,guardFields,crc32,isScope,decode,diagnostics,isFresh,Calibration,isCal,isMeter,view,keys,diagKeys,flags,frequencies,
    levels,pages,modes,statuses,methods,phases,speeds,cal,units,bits,valid};
})();
