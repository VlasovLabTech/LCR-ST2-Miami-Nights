/* Time in the UI is relative to the first report, in ms. Source values stay in SI. */
const limit = 120000;
const finite = Number.isFinite;
const has = (r,flag) => !!r?.flags?.split('|').includes(flag);
const valueOf = (r,key) => key==='angle' ?
  (finite(r.R_ohm) && finite(r.X_ohm) && (r.R_ohm || r.X_ohm) ? Math.atan2(r.X_ohm,r.R_ohm)*180/Math.PI : null) : r[key];
const unitSymbols = {H:'H',F:'F',V:'V',ohm:'Ω',A:'A',Hz:'Hz',ms:'ms',deg:'°',pct:'%',mV:'mV'};
const prefixes = [[1e9,'G'],[1e6,'M'],[1e3,'k'],[1,''],[1e-3,'m'],[1e-6,'µ'],[1e-9,'n'],[1e-12,'p'],[1e-15,'f']];
function scaleFor(value,unit) {
  const size=Math.abs(value);
  let [scale,prefix] = size && ['ohm','H','F','Hz','A','V'].includes(unit)
    ? prefixes.find(([v])=>size>=v*0.99999995) || prefixes.at(-1) : [1,''];
  if(unit==='V' && scale===0.001 && size>=0.1) {scale=1;prefix='';}
  return {scale,unit:tr(prefix)+(tr(unitSymbols[unit])??unit??'')};
}
function number(n,digits=4,keep=false) {
  if(!finite(n)) return '—';
  if(!n) return '0';
  if (Math.abs(n)<0.0001 || Math.abs(n)>=1e7) return n.toExponential(digits-1).replace('.',decimal());
  const dp=Math.min(10,Math.max(0,digits-1-Math.floor(Math.log10(Math.abs(n)))));
  const t=n.toFixed(dp);
  return (keep?t:String(+t)).replace('.',decimal()).replace(/^-/, '−');
}
function quantity(val,unit,digits=4,keep=false) {
  if (!finite(val)) return '—';
  const s=scaleFor(val,unit);
  return number(val/s.scale,digits,keep)+(s.unit?(s.unit==='°'?'':' ')+s.unit:'');
}
function pad(n,len=2) {return String(n).padStart(len,'0');}
function clock(ms,precision=0,full=false) {
  ms=Math.max(0,Math.round(ms));
  const sec=Math.floor(ms/1000);
  return (full || sec>=3600?pad(Math.floor(sec/3600))+':':'')+pad(Math.floor(sec/60)%60)+':'+pad(sec%60)+
    (precision?decimal()+pad(ms%1000,3).slice(0,precision):'');
}
function localISO(d=new Date()) {
  const z=-d.getTimezoneOffset();
  return new Date(+d+z*60000).toISOString().slice(0,-1)+(z<0?'-':'+')+pad(Math.floor(Math.abs(z)/60))+':'+pad(Math.abs(z)%60);
}
const currentMode = r => r.detected && r.detected!=='AUTO' ? r.detected : r.mode;
const labelOf = r => ({R:tr('Resistance'),L:tr('Inductance'),C:tr('Capacitance'),V:tr('Voltage'),D:tr('Forward voltage'),AUTO:tr('Auto detect')})[currentMode(r)] || r.page;
const modeUnit = r => r.unit || ({L:'H',C:'F',D:'V',V:'V',R:'ohm'})[currentMode(r)] || '';
const chNames = {R_ohm:['R','ohm','Resistance, real part'],X_ohm:['X','ohm','Reactance'],
  Z_ohm:['|Z|','ohm','Impedance magnitude'],Q:['Q','','Quality factor'],D:['D','','Dissipation factor'],
  angle:['φ','deg','Phase from X and R'],IF_A:['IF','A','Forward current'],IR_A:['IR','A','Reverse current'],
  VR_V:['VR','V','Reverse voltage'],raw_V:['V raw','V','Before smoothing'],event_ms:['Δt','ms','Duration'],
  battery_mV:['Vbat','mV','Estimated supply voltage']};
function channel(key,r) {
  const [name,unit,label] = key==='value' ?
    [({D:'Vf',V:'U'})[currentMode(r)]||currentMode(r),modeUnit(r),labelOf(r)] : chNames[key];
  return {key,name,unit,label:tr(label)};
}
function channels(r) {
  const k=currentMode(r);
  let rest=['L','R','C'].includes(k)?['R_ohm','X_ohm','Z_ohm','Q','D','angle']:
    k==='D'?['IF_A','IR_A','VR_V']:[];
  if (r.page==='TREND' || r.phase && r.page!=='CONTACT') rest=['raw_V'];
  if (r.phase) rest.push('event_ms');
  if (r.page==='SORTING'||r.page==='CONTACT') rest=rest.filter(x=>!['D','Q'].includes(x));
  return ['value', ...rest, 'battery_mV'].map(key=>channel(key,r));
}
// A change of contact starts a new stroke, not a new time window.
// IF and polarity are readings, not instrument settings.
const contactPlot = r=>r.page==='LCR' || r.page==='D';
function seriesKey(r) {
  return [r.page,r.mode,currentMode(r),modeUnit(r),r.frequency_Hz,r.level_V,r.speed,r.method,r.calibration,
    r.trend_s,r.v_filter_off,r.scope_div,r.scope_gain,r.scope_trigger,r.algorithm,r.zero,r.nominal,r.tolerance_pct,+has(r,'PARALLEL')].join('|');
}
// A track spans this physical quantity for the whole session. Profiles
// within it share a scale but have independent statistics.
const trackKey = r=>currentMode(r)+'|'+modeUnit(r);
const profileKey = r=>[seriesKey(r),+has(r,'VL_ACTIVE'),+has(r,'CONT'),
  +(currentMode(r)==='R' && has(r,'EST'))].join('|');
const measuredPages=['LCR','D','VOLTAGE','SWEEP','SORTING','WATCH','TIMER','CONTACT','TREND','SCOPE'];
const dataOnly = r=>r.fresh && finite(r.value) && measuredPages.includes(r.page) && r.detected!=='AUTO' && !r.sleep;
class Session {
  constructor(title,origin) {
    this.title=title; this.origin=origin; this.rows=[]; this.events=[]; this.notes=[]; this.fresh=[];
    this.start=new Date().toISOString();
    this.lastKey=''; this.series=0;
    this.tracks=new Map(); this.profiles=new Map();
    this.lastContact=new Map();
    this.strokeBreak=true;
  }
  get last() {return this.rows.at(-1);}
  add(r,breakBefore=false) {
    if(this.rows.length>=limit) throw Error(tr('Reached the limit of ') + limit + tr(' packets per session.'));
    const prev=this.last;
    let delta=prev?(r.ms-prev.ms)>>>0:0;
    const restart=!!prev && r.ms<prev.ms && delta>0x7fffffff;
    // Bridge a reboot with the actual arrival times if available. A raw
    // HID file may not have them. Keep both endpoints and leave a path break.
    if (restart) {
      const elapsed=Date.parse(r.time_local)-Date.parse(prev.time_local);
      delta=finite(elapsed) && elapsed>0 ? elapsed : 0;
    }
    r.t=prev?prev.t+delta:0;
    r.i=this.rows.length;
    r.cut=+(breakBefore || restart || !!r.cut);
    r.gap=r.cut || delta>1500 || (r.v_filter_off===1 && delta>35);
    const contact=contactPlot(r);
    r.fresh=ST2.isFresh(r,restart?null:prev) && r.fresh!==0 && !has(r,'STALE')?1:0;
    // The device publishes LCR snapshots every 100 ms. Its measurement
    // sequence can advance several times per publication, even without loss.
    const missing=r.cut || (r.strokeBefore??(delta>175));
    if(!contact || missing || r.status!=='OK' || r.sleep || r.hold ||
       has(r,'STALE') || !finite(r.value) || r.detected==='AUTO')this.strokeBreak=true;
    const event=(label,trigger=false)=>this.events.push({i:r.i,label,trigger});
    if (r.cut) event(()=>restart?tr('Timer reset'):tr('Stream gap'));
    else if(r.gap) event(()=>tr('Pause ') + clock(delta,1));
    if (prev && (r.page!==prev.page || r.mode!==prev.mode)) event(r.page+' · '+r.mode);
    if (r.hold && !prev?.hold) event('HOLD');
    if (prev && r.zero!==prev.zero) event(r.zero?'ZERO':'ZERO OFF');
    if (r.events && (r.page!==prev?.page || r.events!==prev.events)) {
      event(()=>[r.page,r.event_type,(lang==='ru'?'№':'#')+r.events,r.single_step?'1 STEP':finite(r.event_ms)?quantity(r.event_ms,'ms'):''].filter(Boolean).join(' · '),true);
    }
    if (r.page==='TREND' && finite(r.trigger_age_ms) && !finite(prev?.trigger_age_ms)) event(()=>tr('TREND · trigger'),true);
    if (r.guard_mV && !prev?.guard_mV) event(()=>tr('External voltage')+' · '+number(r.guard_c,5)+' '+tr('mV'),true);
    else if (!r.guard_mV && r.status!==prev?.status && ['OPEN','LIMIT'].includes(r.status)) event(r.status);
    if (r.note) this.notes.push(r.i);
    if (restart || (r.cut && !contact) || (prev && ['page','mode','zero','speed','method','calibration','level_V','nominal','tolerance_pct']
      .some(k=>prev[k]!==r[k])) ||
      (r.page!=='SWEEP' && ((prev && prev.frequency_Hz!==r.frequency_Hz) ||
       (!contact && has(r,'NEW') && r.fresh && r.detected!=='V')))) this.lastKey='';
    if (dataOnly(r)) {
      // SWEEP restarts the meter for each row. Split the traces by frequency
      // in the plot while keeping the five rows together for the table.
      const key=r.page==='SWEEP'?'sweep':seriesKey(r);
      if (key!==this.lastKey) {this.series=r.i;this.lastKey=key;}
      this.fresh.push(r.i);
    } else if (!this.lastKey) this.series=r.i;
    r.series=this.series;
    // Keep an index, not a copy of the old value. The meter, log and CSV
    // still show OPEN/BUSY, even when browsing an older part of a recording.
    r.plotAt=r.i;
    r.track=r.profile=null;
    r.stroke=false;
    if(contact && dataOnly(r)){
      const key=trackKey(r),settings=profileKey(r);
      if(!this.tracks.has(key))this.tracks.set(key,r.i);
      if(!this.profiles.has(settings))this.profiles.set(settings,r.i);
      r.track=this.tracks.get(key);
      r.profile=this.profiles.get(settings);
      r.stroke=this.strokeBreak || prev?.profile!==r.profile || has(r,'NEW') ||
        (currentMode(r)==='D' && prev?.reverse!==r.reverse);
      this.strokeBreak=false;
      this.lastContact.set(r.mode,r.i);
    }else if(contact){
      // A BUSY/OPEN snapshot can already carry the *next* VL tune and
      // lack a detected mode or unit. Keep the last actual reading.
      r.plotAt=this.lastContact.get(r.mode)??r.i;
      const sample=this.rows[r.plotAt];
      if(sample && !this.strokeBreak){
        if(r.seq!==sample.seq || trackKey(r)!==trackKey(sample) || profileKey(r)!==profileKey(sample))
          this.strokeBreak=true;
        else r.profile=sample.profile; // repeated publication of the same sample
      }
    }else if(!measuredPages.includes(r.page)){
      const last=this.rows[this.fresh.at(-1)];
      if(last && contactPlot(last))r.plotAt=last.i;
    }
    this.rows.push(r);
    return r;
  }
  mark(i,note) {
    const row=this.rows[i];
    row.note=note.trim().slice(0,180);
    this.notes=this.notes.filter(n=>n!==i);
    if(row.note) {this.notes.push(i);this.notes.sort((a,b)=>a-b);}
  }
  atTime(t,nearest=false) {
    let lo=0, hi=this.rows.length-1;
    while(lo<hi) {
      const mid=(lo+hi)>>1;
      if(this.rows[mid].t<t) lo=mid+1; else hi=mid;
    }
    if (nearest && lo && t-this.rows[lo-1].t<this.rows[lo].t-t) lo--;
    return lo;
  }
  // Upper bound includes every packet with this timestamp, only up to the
  // selected row. An index from atTime() would pick the *first* equal time.
  throughTime(t,last) {
    let lo=0, hi=last+1;
    while(lo<hi){
      const mid=(lo+hi)>>1;
      if(this.rows[mid].t<=t)lo=mid+1;else hi=mid;
    }
    return lo-1;
  }
  static load(meta,rows) {
    const s=new Session(meta.title,meta.origin);
    s.start=meta.start;
    for(const r of rows) s.add(r);
    return s;
  }
}
function stats(values) {
  let min=Infinity,max=-Infinity,mean=0,m2=0,n=0;
  for(const x of values) if(finite(x)) {
    min=Math.min(min,x); max=Math.max(max,x);
    const d=x-mean;mean+=d/++n;m2+=d*(x-mean);
  }
  return n?{n,min,max,mean,span:max-min,sigma:Math.sqrt(Math.max(0,m2/n))}:{n:0};
}

function quote(s) {
  if (s==null) return '';
  if (typeof s==='number') return Number.isInteger(s)?String(s):String(+s.toPrecision(9));
  const safe=/^[\s]*[=@+\-]/.test(s)?"'"+s:s;
  return /[";\r\n]/.test(safe)?'"'+safe.replaceAll('"','""')+'"':safe;
}
function csv(rows,source) {
  const columns=rows.some(row=>row.guard_mV)?[...ST2.keys,...ST2.guardFields]:ST2.keys;
  // A filtered CSV omits both OPEN packets and harmless repeats. Store
  // stroke boundaries separately from a USB interruption (break_before).
  const sparse=rows.some((r,i)=>r.strokeBefore!=null || (i && r.track!=null && r.i!==rows[i-1].i+1));
  const lines=[[...columns,'source','break_before',...(sparse?['stroke_before']:[]),'note'].join(';')];
  for (const r of rows) {
    const stroke=sparse?[r.track==null?'':+r.stroke]:[];
    lines.push([...columns.map(k=>quote(r[k])),quote(source),r.cut||0,...stroke,quote(r.note)].join(';'));
  }
  return '\uFEFF'+lines.join('\r\n')+'\r\n';
}
function* parseCSV(text) {
  let row=[],field='',q=false;
  for (let i=text.charCodeAt(0)===0xfeff?1:0; i<=text.length;i++) {
    const c=text[i];
    if (c==='"') {
      if(q && text[i+1]==='"') {field+='"'; i++;}
      else q=!q;
    } else if (!q && (c===';' || c==='\n' || c==='\r' || i===text.length)) {
      row.push(field);field='';
      if(c!==';') {if(row.length>1 || row[0]) yield row;row=[];}
    } else field+=c;
    if (row.length>256 || field.length>2048) throw Error(tr('CSV field too long.'));
  }
  if(q) throw Error(tr('Unclosed quotes in CSV.'));
}
const textFields=new Set('time_local page mode detected status unit speed method calibration flags algorithm phase event_type trace y_scale watch adc_mode accel_addr'.split(' '));
function readCSV(text,title) {
  const s=new Session(title,'csv'), reader=parseCSV(text), header=reader.next().value;
  const need='seq ms page mode detected status value unit hold'.split(' ');
  ST2.valid(header && new Set(header).size===header.length && need.every(k=>header.includes(k)),tr('Select an ST2B CSV file with semicolon separators.'));
  const indexes=[...ST2.keys,...ST2.guardFields].map(k=>[k,header.indexOf(k)]).filter(x=>x[1]!==-1);
  const mark=header.indexOf('note'), gap=header.indexOf('break_before'), origin=header.indexOf('source');
  const stroke=header.indexOf('stroke_before');
  for(const fields of reader) {
    const row={}, n=s.rows.length+2;
    const check=ok=>ST2.valid(ok,tr('Invalid data on line ')+n+'.');
    check(fields.length===header.length);
    for(const [k,i] of indexes) {
      const f=fields[i].trim();
      if(textFields.has(k)) {check(f.length<=120);row[k]=f;}
      else {row[k]=f===''?null:Number(f.replace(',','.'));check(row[k]===null || finite(row[k]));}
    }
    check(['ms','seq'].every(k=>Number.isInteger(row[k]) && row[k]>=0 && row[k]<=0xffffffff) &&
      ST2.pages.includes(row.page) && row.page!=='RESERVED' && ST2.statuses.includes(row.status) &&
      ST2.modes.includes(row.mode) && ST2.modes.includes(row.detected) && ST2.units.includes(row.unit) &&
      ST2.bits.every(k=>row[k]==null || row[k]===0 || row[k]===1));
    if(row.page==='SCOPE')check(ST2.profile(row.scope_div,row.scope_gain,row.scope_trigger) &&
      [0,1,2,3].includes(row.scope_flags) && Math.abs(row.scope_Hz-4e7/ST2.divUs[row.scope_div])<1);
    if(row.v_filter_off!=null)check(row.page==='VOLTAGE' && row.v_filter_off===1);
    if(row.guard_mV!=null)check(ST2.isGuard(row,-row.guard_mV,row.guard_ref,row.guard_a,row.guard_b,row.guard_c));
    if(stroke>=0 && fields[stroke]!==''){
      check(['0','1'].includes(fields[stroke]));
      row.strokeBefore=Number(fields[stroke]);
    }
    if(fields[origin]==='demo') s.origin='demo';
    if (mark>=0) row.note=fields[mark].replace(/^'(?=\s*[=+@-])/,'').slice(0,180);
    if (!['OK','MEM','ADJ'].includes(row.status)) row.value=null;
    s.add(row,fields[gap]==='1');
  }
  ST2.valid(s.last,tr('No readings in CSV.'));
  return s;
}
function readHID(buffer,title) {
  ST2.valid(buffer.byteLength && !(buffer.byteLength%64),tr('Expected complete 64-byte ST2B or CAL packets.'));
  const s=new Session(title,'hid'), rx=new ST2.Calibration();
  for(let offset=0;offset<buffer.byteLength;offset+=64) {
    const v=new DataView(buffer,offset,64);
    if (ST2.isScope(v)) continue;
    if (ST2.isCal(v)) rx.push(v);
    else {
      try {s.add(ST2.decode(v));}
      catch(e) {throw Error(tr('Packet ')+(offset/64+1)+'. '+e.message);}
    }
  }
  ST2.valid(s.last || rx.done,tr('Incomplete calibration transfer. Two matching passes are required.'));
  return {s,rx};
}

// Shared by archive import and the live session. Each input must end on a
// complete line. A marker belongs to the first sample after its timestamp.
function aiReader(s,add=(row,cut)=>s.add(row,cut)) {
  let start,diag,diagAt,cut=false,last=-1,closed=false,notes=[];
  function bytes(hex,size) {
    ST2.valid(typeof hex==='string' && hex.length===size*2 && /^[0-9a-f]+$/i.test(hex),tr('Corrupt AI Mode packet.'));
    return Uint8Array.from(hex.match(/../g),v=>parseInt(v,16));
  }
  function flushNotes() {
    if(notes.length && s.last)s.mark(s.last.i,[s.last.note,...notes].filter(Boolean).join(' · '));
    notes=[];
  }
  return line=>{
    if(line===null)return flushNotes();
    ST2.valid(line.length<4096,tr('AI Mode line too long.'));
    const e=JSON.parse(line);
    ST2.valid(!closed && Number.isSafeInteger(e?.t) && e.t>=last,tr('AI Mode records are out of sequence.'));
    last=e.t;
    if(start===undefined) {
      start=Date.parse(e.at);
      ST2.valid(e.type==='start' && e.format==='ST2AI/1' && finite(start),tr('Select an ST2AI/1 file.'));
      s.start=e.at;
      if(typeof e.label==='string' && e.label) notes.push(e.label);
    } else if(e.type==='gap') {
      cut=true;
      diag=null;
    } else if(e.type==='diag') {
      diag=ST2.diagnostics(bytes(e.raw,48));
      diagAt=e.t;
    } else if(e.type==='mark') {
      ST2.valid(typeof e.label==='string',tr('Invalid AI Mode marker.'));
      notes.push(e.label);
    } else if(e.type==='sample') {
      const row=ST2.decode(bytes(e.raw,64));
      if(diag && e.t-diagAt<2400) Object.assign(row,diag);
      row.time_local=localISO(new Date(start+e.t));
      if(notes.length) {row.note=notes.join(' · ').slice(0,180);notes=[];}
      if(has(row,'STALE'))row.fresh=0;
      add(row,cut);
      cut=false;
    } else if(e.type==='stop') {
      closed=true;
      flushNotes();
    }
    else throw Error(tr('Unknown AI Mode record.'));
    return e;
  };
}
function readAI(text,title) {
  const s=new Session(title,'ai'),accept=aiReader(s);
  for(const line of text.slice(0,text.lastIndexOf('\n')+1).split('\n')) if(line)accept(line);
  accept(null);
  ST2.valid(s.last,tr('No ST2B packets in this AI Mode recording yet.'));
  return s;
}
