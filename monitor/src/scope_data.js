/* SCP1 is independent of ST2B measurements and ST2BLOG diagnostics. */
const ScopeData=(()=>{
  const keys=['U','I','J1','DAC'];
  const metadata='seq ms refSum hz step dacStep blocks fi level gu gi wave side ref amp mode'.split(' ');
  const guardFor=tag=>scopeWindows.guard[tag==='54'?'52':tag];
  function check(ok){if(!ok)throw Error(tr('Invalid or incomplete scope frame.'));}
  // Page 18 uses its own header. Byte 42 here is unrelated to the
  // historical tag in the high byte of refSum in LCR captures.
  function validateScope(f){
    check(ST2.profile(f.div,f.gu,f.trigger) && f.hz===144000000 && f.step===ST2.divUs[f.div]*144/40 &&
      f.refSum>=16384 && f.refSum<=49152 && f.amp>0 && f.amp<=65535 &&
      f.seq<=0xffffffff && f.ms<=0xffffffff && f.flags<=3 &&
      (f.flags&2?f.trigger!==0 && f.position===100:f.position===255) &&
      f.J1.length===400 && f.J1.every(v=>Number.isInteger(v) && v>=0 && v<=4095));
    return Object.assign(f,{wave:5,side:4,mode:5,fi:0,level:0,gi:1,ref:10000,blocks:0,
      dacStep:0,jgain:f.gu,pa2:f.refSum/16,U:[],I:[],DAC:[],times:[]});
  }
  function setup(ticket,div,gain,trigger){
    check(Number.isInteger(ticket) && ticket>0 && ticket<=0xffffffff &&
      ST2.profile(div===255?0:div,gain===0?1:gain,trigger===255?0:trigger));
    const a=new Uint8Array(48),v=new DataView(a.buffer);
    a.set(new TextEncoder().encode('ST2SCP02'));
    [ticket,div,gain,trigger].forEach((value,i)=>v.setUint32(8+4*i,value,true));
    v.setUint32(44,ST2.crc32(a.subarray(0,44)),true);
    return a;
  }
  function validate(f) {
    check(metadata.every(k=>Number.isSafeInteger(f[k]) && f[k]>=0 && f[k]<=0xffffffff));
    const dc=f.wave===4, n=dc?32:400;
    check(f.fi<5 && f.level<4 && f.wave<=4 && f.mode<6 && [100,10000].includes(f.ref));
    const contact=f.side===4;
    if(contact)check(f.mode===1 && !f.wave && f.fi===3 && f.level===1 &&
      f.gu===1 && f.gi===1 && f.ref===100 && !f.J1.length && !f.amp);
    if(f.lab || f.side===3){
      check([1,2].includes(f.lab) && f.side===3 && !f.wave && f.mode<=3 && f.jgain===f.lab-1);
      check(f.interval===[1,1,5,10,16][f.fi] && !!f.J1.length===(f.lab===2) && !!f.tail===(f.blocks>1));
      if(f.tail)for(const k of ['U','I','J1']){
        check(f.tail[k].length===f[k].length && f.tail[k].every(v=>Number.isInteger(v) && v>=0 && v<=4095));
      }
    }
    check([f.gu,f.gi].every(v=>v>0 && v<=128 && !(v&(v-1))));
    check(f.U.length===n && f.I.length===(dc?0:n) && (!f.J1.length||!dc && f.J1.length===n));
    for(const k of keys) check(f[k].every(v=>Number.isInteger(v) && v>=0 && v<=(dc?65535:4095)));
    if(dc) {
      check(!f.DAC.length && !f.step && !f.dacStep && f.hz===1000 && f.refSum<=20*65535);
      check(f.times.length===n && f.times[0]===0 && f.times.every((t,i)=>Number.isInteger(t) && t<=3500 && (!i||t>=f.times[i-1])) && f.times.at(-1)>0);
    }else{
      check(f.hz===144000000 && f.step===[7200,6000,720,72,36][f.fi] && f.blocks===(contact?1:[1,1,1,5,21][f.fi]));
      check(!f.DAC.length || f.DAC.length===[400,400,400,200,36][f.fi] && f.dacStep*f.DAC.length*ST2.frequencies[f.fi]===f.hz);
    }
    const tag=(f.refSum>>>24).toString(16).padStart(2,'0');
    if(dc){
      // The single oversampled PA1 series is J1. PA2 is a scalar reference.
      f.J1=f.U;f.U=[];
    }
    if(f.lab===2 && tag==='53'){
      // This historical third array is not J1. Keep it only for lossless CSV.
      for(const buffer of f.tail?[f,f.tail]:[f]){
        buffer.aux=buffer.J1;buffer.J1=[];
      }
    }else if(f.lab===2 && guardFor(tag)){
      f.guardWindows=guardFor(tag)[ST2.frequencies[f.fi]];
      f.j1Block=(f.refSum>>>16)&127;
      f.pa2=(f.refSum&65535)/16;
      f.guardWarn=!!(f.refSum&0x800000);
      check(f.guardWindows && f.j1Block>=(f.tail?2:1) && f.j1Block<=f.blocks && f.pa2>=1024 && f.pa2<=3072);
    }
    return f;
  }
  function unpack(bytes){
    const v=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
    const b=i=>v.getUint8(i),w=i=>v.getUint16(i,true),u=i=>v.getUint32(i,true);
    const n=w(24),points=w(26),channels=b(41),wave=b(34);
    if(wave===5){
      check(bytes.length===864 && !bytes.subarray(848).some(Boolean) && b(42)===83 && b(43)===1 &&
        channels===1 && n===400 && !points && !w(28) && !u(20) && !b(30) && !b(31) &&
        b(33)===1 && b(35)===4 && w(36)===10000 && b(40)===5);
      return validateScope({seq:u(0),ms:u(4),refSum:u(8),hz:u(12),step:u(16),gu:b(32),amp:w(38),
        div:b(44),trigger:b(45),flags:b(46),position:b(47),J1:Array.from({length:400},(_,i)=>w(48+2*i))});
    }
    check(channels>=1 && channels<=3 && points<=400 && n<=400);
    check(wave===4?channels===1 && !points:channels>=2 && points);
    const lab=b(43),copies=b(46)||1;
    if(lab)check(b(42)===74 && b(47)===1 && copies===(w(28)>1?2:1) && b(46)===copies);
    else check(!bytes.subarray(42,48).some(Boolean));
    const size=48+2*(n*channels*copies+points+(wave===4?n:0));
    const extended=bytes.length!==48*Math.ceil(size/48);
    if(extended){
      check(lab===2 && wave===0 && n===400 && b(30)<3 && (u(8)>>>24)===0x55 &&
        u(size)===0x21313154 && u(size+16)===0x31314341 && w(size+20)===[75,75,60][b(30)] &&
        w(size+22)===400 && w(size+24)===[3840,3200,480][b(30)] &&
        w(size+26)<=w(size+28) && w(size+28)<=4095 &&
        (w(size+14)>>>2)===u(size+44) && (u(size+44)&32)!==0);
      const end=size+48+2*w(size+22);
      check(bytes.length===48*Math.ceil((end+8)/48) && !bytes.subarray(end+8).some(Boolean));
    }
    let offset=48;
    function take(count){return Array.from({length:count},()=>{offset+=2;return w(offset-2);});}
    const f={seq:u(0),ms:u(4),refSum:u(8),hz:u(12),step:u(16),dacStep:u(20),
      blocks:w(28),fi:b(30),level:b(31),gu:b(32),gi:b(33),wave,side:b(35),ref:w(36),amp:w(38),mode:b(40),
      U:take(n),I:take(channels>=2?n:0),J1:take(channels===3?n:0),DAC:take(points),times:take(wave===4?n:0)};
    if(lab)Object.assign(f,{lab,interval:b(44),jgain:b(45)});
    if(copies===2)f.tail={U:take(n),I:take(n),J1:take(channels===3?n:0)};
    if(extended){
      offset=size+48;
      f.fastJ1=take(w(size+22));
      check(f.fastJ1.every(x=>x>=w(size+26)&&x<=w(size+28)));
      f.fastStep=w(size+20);
      f.acFlags=u(size+44);
    }
    return validate(f);
  }
  class Receiver {
    constructor(id,saveWire=false){this.id=id;this.next=0;this.saveWire=saveWire;}
    push(v){
      if(v.getUint32(4,true)!==this.id)return null;
      const i=v.getUint16(8,true),n=v.getUint16(10,true);
      const bytes=new Uint8Array(v.buffer,v.byteOffset,v.byteLength);
      check(ST2.isScope(v) && i===this.next && i<n && n<=110 && ST2.crc32(bytes.subarray(0,60))===v.getUint32(60,true));
      if(!i)this.data=new Uint8Array(48*n);
      check(this.data.length===48*n);
      if(this.saveWire && n===18){
        if(!i)this.wire=new Uint8Array(64*n);
        this.wire.set(bytes,64*i);
      }
      this.data.set(bytes.subarray(12,60),48*i);
      return ++this.next===n?unpack(this.data):null;
    }
  }
  // AI live view and offline journals carry the same base64 HID reports.
  function decode(raw){
    check(typeof raw==='string' && raw.length<=4*Math.ceil(110*64/3));
    const bytes=Uint8Array.from(atob(raw),c=>c.charCodeAt(0));
    check(bytes.length>=64 && bytes.length%64===0);
    const header=new DataView(bytes.buffer);
    check(header.getUint16(10,true)*64===bytes.length);
    const ticket=header.getUint32(4,true),receiver=new Receiver(ticket);
    let frame;
    for(let i=0;i<bytes.length;i+=64){
      const packet=new DataView(bytes.buffer,i,64);
      check(packet.getUint32(4,true)===ticket);
      frame=receiver.push(packet);
    }
    check(!!frame);
    return frame;
  }
  function journal(text){
    const lines=text.split(/\r?\n/),counts=[],rawVoltage=[];
    // A snapshot taken during a write may end in an unfinished JSON object.
    if(!lines.at(-1))lines.pop();
    for(let i=0;i<lines.length;i++){
      let row;
      try{row=JSON.parse(lines[i]);}
      catch(e){
        if(i!==lines.length-1 || text.endsWith('\n'))throw e;
        lines.pop();break;
      }
      check(Number.isSafeInteger(row.count) && row.count>0 && typeof row.raw==='string');
      counts.push(row.count);rawVoltage.push(row.v_filter_off===1);
      lines[i]=row.raw;
    }
    check(lines.length>0);
    return {length:lines.length,counts,at:i=>{
      const f=decode(lines[i]);
      if(f.wave===4 && rawVoltage[i])f.rawVoltage=true;
      return f;
    }};
  }
  // Keep the wire frame intact for export. The second buffer contains final
  // U/I but a separate, metadata-selected J1 block in a quiet capture.
  const mean=v=>v.reduce((sum,x)=>sum+x,0)/v.length;
  function view(f,last,edgeJ1){
    const v=f.tail && last?{...f,...f.tail,last:true}:{...f};
    if(f.j1Block){
      const w=f.guardWindows;
      v.guardSelected=!f.tail || !edgeJ1;
      v.j1Index=v.guardSelected?f.j1Block:(w.firstBlock??1);
      const samples=v.guardSelected && f.tail?f.tail.J1:f.J1;
      v.j1Offset=w.offset||0;
      v.J1=v.j1Offset?samples.slice(v.j1Offset):samples;
    }
    return v;
  }
  // The trip window is the only outline. DC can use a longer interval.
  function windows(f){
    return f.guardSelected?{J1:{range:f.guardWindows.trip}}:{};
  }
  // Legacy J1 estimates are for display only. They are not Guard samples.
  function j1Cycle(f){
    if(f.lab!==2 || f.jgain!==1 || f.side!==3 || f.wave!==0 || f.mode>3 || !f.J1.length)return null;
    const guard=f.guardSelected?f.guardWindows:null;
    const offset=f.j1Offset||0;
    const sample=([first,end])=>f.J1.slice(first-offset,end-offset);
    const a=sample(guard?.warning||scopeWindows.legacyCycle[ST2.frequencies[f.fi]]);
    const min=Math.min(...a),max=Math.max(...a);
    return {n:a.length,mean:mean(a),min,max,clipped:min<=16||max>=4079,
      tripMean:guard?mean(sample(guard.trip)):null,preMean:guard?mean(sample(guard.pre)):null};
  }
  // Match the waveform estimator on the meter. Interpolation only estimates
  // a crossing time. No interpolated voltages enter the trace or the CSV.
  function signalHz(f,lo,hi){
    if(f.wave!==5 || hi-lo<6 || f.flags&1)return null;
    const mid=(lo+hi)/2,band=.12*(hi-lo),t=[];
    let armed=false,cross;
    for(let i=1;i<f.J1.length;i++){
      const a=f.J1[i-1],b=f.J1[i];
      if(a<=mid-band){armed=true;cross=null;}
      if(!armed)continue;
      if(a<mid && b>=mid)cross=i-1+(mid-a)/(b-a);
      if(b>=mid+band && cross!=null){t.push(cross);armed=false;}
    }
    const gaps=t.slice(1).map((v,i)=>v-t[i]);
    if(!gaps.length || Math.min(...gaps)<5 || Math.max(...gaps)>1.2*Math.min(...gaps))return null;
    return f.hz/f.step*gaps.length/(t.at(-1)-t[0]);
  }
  // Nominal SI units per ADC count. DC uses the oversampled PA1 result.
  // U/I are independent PGA windows. Rref is the meter's current multiplier.
  function unitsPerCode(f,k){
    if(f.wave===5)return k==='J1'?21*3.3/4095/f.gu*(f.amp/32768):null;
    if(f.wave===4)return k==='J1'?3.3/4095*21/16:null;
    if(k==='U')return 3.3/4095/f.gu;
    if(k==='I' && f.wave!==4)return 3.3/4095/f.gi/f.ref;
    return null;
  }
  const j1mv=codes=>codes*220/13;
  // Legacy captures do not include a DAC table. Only decode their 1 kHz layout.
  function legacy(r,data){
    return validate({seq:+r.seq,ms:+r.tick_ms,refSum:0,hz:144000000,step:720,dacStep:0,blocks:1,
      fi:+r.fi,level:+r.level,gu:+r.gu,gi:+r.gi,wave:r.waveform && r.waveform!=='sine'?1:0,
      side:0,ref:+r.ref_ohm,amp:0,mode:4,U:data[0],I:data[1],J1:data[2],DAC:[],times:[]});
  }
  // Generated locally. A 10 Hz sine at 800 samples/s for 50 ms/div.
  function example(){
    return validateScope({seq:1, ms:0, refSum:2048*16, hz:144000000, step:180000,
      gu:16, amp:32768, div:11, trigger:1, flags:2, position:100,
      J1:Array.from({length:400},(_,i)=>2048+Math.round(139*Math.sin((i-100)*Math.PI/40)))});
  }
  function time(f,k,i,sequential=false){
    if(f.wave===5)return i*f.step/144;
    if(f.wave===4)return f.times[i]*1000;
    const slot=f.lab===2?['J1','U','I'].indexOf(k):keys.indexOf(k);
    let block=f.last?f.blocks:1;
    if(k==='J1' && f.j1Block)block=f.j1Index??(f.last?f.j1Block:f.guardWindows.firstBlock??1);
    const start=sequential && k!=='DAC'?(slot*f.blocks+block-1)*400*f.step:0;
    return (start+i*(k==='DAC'?f.dacStep:f.step))*1e6/f.hz;
  }
  const header=['scope',...metadata,'index','U_us','I_us','J1_us','DAC_us',...keys].join(';');
  const rawVoltageHeader=header+';v_filter_off';
  const labHeader=header+';lab;interval;jgain;U_last;I_last;J1_last;U_last_us;I_last_us;J1_last_us';
  // Read the two older experimental CSV layouts, but only write neutral
  // auxiliary columns for archived samples that never came from J1.
  const mixedHeader=labHeader+';I_pause;I_pause_us';
  const ch1Header=labHeader+';CH1_I;CH1_I_us;CH1_U;CH1_U_us';
  const auxHeader=labHeader+';aux_adc;aux_last_adc';
  const singleMeta=['seq','ms','refSum','hz','step','gu','amp','div','trigger','flags','position'];
  const singleHeader='scope;seq;ms;PA2_sum16;timer_Hz;step_ticks;gain;cal_Q15;division_index;trigger;flags;trigger_index;index;J1_us;J1;J1_V';
  function singleCsv(f){
    const base=['SCP1-V1',...singleMeta.map(k=>f[k])];
    const factor=unitsPerCode(f,'J1');
    return '\uFEFF'+[singleHeader,...f.J1.map((v,i)=>[...base,i,time(f,'J1',i),v,
      (v-f.pa2)*factor].join(';'))].join('\r\n')+'\r\n';
  }
  function readSingle(lines){
    check(lines.length===400);
    const f={J1:[]};
    lines.forEach((s,i)=>{
      const row=s.split(';');
      check(row.length===16 && row[0]==='SCP1-V1' && +row[12]===i && row.slice(1,13).every(v=>/^\d+$/.test(v)));
      singleMeta.forEach((k,j)=>{
        const value=+row[j+1];
        check(Number.isSafeInteger(value) && (!i || f[k]===value));
        f[k]=value;
      });
      check(row[13]!=='' && +row[13]===i*f.step/144 && /^\d+$/.test(row[14]));
      f.J1.push(+row[14]);
    });
    validateScope(f);
    return {length:1,at:()=>f};
  }
  function csv(f){
    if(f.wave===5)return singleCsv(f);
    const offset=f.guardWindows?.offset||0;
    const rows=[f.rawVoltage?rawVoltageHeader:f.aux||offset?auxHeader:f.lab?labHeader:header],last={...f,last:true};
    for(let i=0;i<(f.wave===4?f.J1:f.U).length;i++){
      const row=['SCP1',...metadata.map(k=>f[k]),i,...keys.map(k=>i<f[k].length?+time(f,k,i,true).toFixed(6):''),...keys.map(k=>f[k][i]??'')];
      if(f.rawVoltage)row.push(1);
      if(f.lab)row.push(f.lab,f.interval,f.jgain,...keys.slice(0,3).map(k=>f.tail?.[k][i]??''),
        ...keys.slice(0,3).map(k=>f.tail?.[k].length?+time(last,k,i,true).toFixed(6):''));
      if(f.aux)row.push(f.aux[i],f.tail?.aux[i]??'');
      if(offset){
        const code=metadata.length+2+keys.length+keys.indexOf('J1');
        row.push(i<offset?row[code]:'','');
        if(i<offset)row[code]=row[code-keys.length]='';
      }
      rows.push(row.join(';'));
    }
    return rows.join('\r\n')+'\r\n';
  }
  function read(text){
    if(text.trimStart().startsWith('{'))return journal(text.trimStart());
    const lines=text.replace(/^\uFEFF/,'').trim().split(/\r?\n/);
    const first=lines.shift(),cols=first.split(';');
    if(first===singleHeader)return readSingle(lines);
    if(first===header || first===rawVoltageHeader || first===labHeader || first===mixedHeader || first===ch1Header || first===auxHeader){
      const f={U:[],I:[],J1:[],DAC:[],times:[]};
      lines.forEach((s,i)=>{
        const values=s.split(';');
        check(values.length===cols.length && values[0]==='SCP1' && +values[metadata.length+1]===i);
        metadata.forEach((k,j)=>{
          check(values[j+1]!=='' && (!i || f[k]===+values[j+1]));
          f[k]=+values[j+1];
        });
        if(first===rawVoltageHeader){
          check(f.wave===4 && values.at(-1)==='1');f.rawVoltage=true;
        }
        if(f.wave===4){
          // Legacy CSV stored the only DC series under U.
          const label=values[cols.indexOf('J1')]!==''?'J1':'U';
          const timestamp=values[cols.indexOf(label+'_us')];
          check(timestamp!=='');
          f.times.push(+timestamp/1000);
          if(label==='J1'){
            check(values[cols.indexOf('U')]==='');
            values[cols.indexOf('U')]=values[cols.indexOf('J1')];
            values[cols.indexOf('J1')]='';
          }
        }
        const tag=f.refSum>>>24;
        if(first===ch1Header){
          check(tag===0x53 && f.fi<5);
          const split=f.fi<3?150:0;
          const a=values[cols.indexOf('CH1_I')],b=values[cols.indexOf('CH1_U')];
          check(values[cols.indexOf('J1')]==='' && values[cols.indexOf('J1_last')]==='');
          check((a!=='')===(!split || i<split) && (b!=='')===(!split || i>=split));
          values[cols.indexOf('J1')]=a||b;
          if(!split)values[cols.indexOf('J1_last')]=b;
        }else if(first===auxHeader && tag===0x53){
          check(!values[cols.indexOf('J1')] && !values[cols.indexOf('J1_last')]);
          values[cols.indexOf('J1')]=values[cols.indexOf('aux_adc')];
          values[cols.indexOf('J1_last')]=values[cols.indexOf('aux_last_adc')];
        }else if(first===mixedHeader || first===auxHeader){
          const offset=guardFor(tag.toString(16))?.[ST2.frequencies[f.fi]]?.offset;
          check(offset);
          const code=values[cols.indexOf(first===mixedHeader?'I_pause':'aux_adc')];
          check((code!=='')===(i<offset) && (values[cols.indexOf('J1')]==='')===(i<offset));
          if(i<offset)values[cols.indexOf('J1')]=code;
        }
        keys.forEach(k=>{const v=values[cols.indexOf(k)];if(v!=='')f[k].push(+v);});
        if(first!==header && first!==rawVoltageHeader){
          for(const k of ['lab','interval','jgain']){
            const v=values[cols.indexOf(k)];
            check(v!=='' && (!i||f[k]===+v));
            f[k]=+v;
          }
          check(f.lab===1 || f.lab===2);
          if(f.blocks>1)f.tail??={U:[],I:[],J1:[]};
          for(const k of ['U','I','J1']){
            const v=values[cols.indexOf(k+'_last')];
            if(v!==''){check(!!f.tail);f.tail[k].push(+v);}
          }
        }
      });
      check(lines.length===f.U.length);
      validate(f);
      return {length:1,at:()=>f};
    }
    const starts=keys.slice(0,3).map(k=>cols.indexOf(k+'_000'));
    check(lines.length && starts.every((n,i)=>n>=0 && cols[n+399]===keys[i]+'_399'));
    return {length:lines.length,at:i=>{
      const values=lines[i].split(';');
      check(values.length===cols.length);
      const row=Object.fromEntries(cols.slice(0,starts[0]).map((k,j)=>[k,values[j]]));
      return legacy(row,starts.map(n=>values.slice(n,n+400).map(x=>x===''?NaN:+x)));
    }};
  }
  return {Receiver,setup,signalHz,unitsPerCode,decode,view,windows,j1Cycle,j1mv,keys,example,time,csv,read};
})();
