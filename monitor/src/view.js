const $=id=>document.getElementById(id);
const $$=sel=>[...document.querySelectorAll(sel)];
const paths={
 search:'M17 10a7 7 0 1 1-14 0 7 7 0 1 1 14 0Zm-2 5 6 6',
 keyboard:'M2 5h20v14H2zM5 9h.1M9 9h.1M13 9h.1M17 9h.1M5 12h.1M9 12h.1M13 12h.1M17 12h.1M8 15h8',
 scope:'M2 12h3c2 0 2-8 5-8s2 16 6 16c3 0 2-8 5-8h1',
 fold:'M4 5h16M6 16l6-6 6 6',
 begin:'M6 5v14M19 5l-9 7 9 7Z',
 target:'M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0ZM17 12a5 5 0 1 1-10 0 5 5 0 1 1 10 0ZM12 12h.1',
 wave:'M2 12h5l3-9 4.5 18L18 12h4',
 folder:'M2 7V5a1 1 0 0 1 1-1h6l2 2h10a1 1 0 0 1 1 1v11a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V7zm0 2h20',
 chip:'M7 5h10q2 0 2 2v10q0 2-2 2H7q-2 0-2-2V7q0-2 2-2zm2 4h6v6H9zM9 2v3m6-3v3M9 19v3m6-3v3M2 9h3m-3 6h3m14-6h3m-3 6h3',
 upload:'M4 15v4q0 2 2 2h12q2 0 2-2v-4M7 8l5-5 5 5m-5-5v12',
 download:'M4 15v4q0 2 2 2h12q2 0 2-2v-4M7 10l5 5 5-5m-5 5V3',
 help:'M22 12a10 10 0 1 1-20 0 10 10 0 0 1 20 0ZM9.1 8.6a3 3 0 1 1 4.2 2.8c-1 .6-1.3 1-1.3 2M12 17v.1',
 usb:'M12 18V3M9.6 5.5 12 3l2.4 2.5M12 15l-6-4V9m6 5 6-4V7M14 20a2 2 0 1 1-4 0 2 2 0 0 1 4 0ZM7.5 8a1.5 1.5 0 1 1-3 0 1.5 1.5 0 0 1 3 0Zm9-4h3v3h-3z',
 clock:'M22 12a10 10 0 1 1-20 0 10 10 0 0 1 20 0ZM12 6v6l4 2',
 signal:'M3 19v-3m5 3v-7m5 7V8m5 11V4',
 battery:'M3 6h15q1 0 1 1v10q0 1-1 1H3q-1 0-1-1V7q0-1 1-1ZM22 10v4M5 9v6m3-6v6m3-6v6m3-6v6',
 pause:'M7.5 5h2v14h-2zm7 0h2v14h-2z',play:'M6 4v16l14-8Z',mark:'M5 4q0-1 1-1h12q1 0 1 1v17l-7-4-7 4Z',
 down:'m6 9 6 6 6-6',left:'m14 6-6 6 6 6',right:'m10 6 6 6-6 6',end:'M18 5v14M5 5l9 7-9 7Z',
 cursor:'M6 3v18M18 3v18M3 6h6m6 12h6M9 12h6',
 sliders:'M3 6h9m4 0h5M3 12h3m4 0h11M3 18h11m4 0h3M16 6a2 2 0 1 1-4 0 2 2 0 1 1 4 0ZM10 12a2 2 0 1 1-4 0 2 2 0 1 1 4 0ZM18 18a2 2 0 1 1-4 0 2 2 0 1 1 4 0Z',
 expand:'M3 9V4q0-1 1-1h5m6 0h5q1 0 1 1v5M3 15v5q0 1 1 1h5m6 0h5q1 0 1-1v-5',collapse:'M9 3v6H3m12-6v6h6M3 15h6v6m12-6h-6v6',
 list:'M8 5h13M8 12h13M8 19h13M3 5h.2M3 12h.2M3 19h.2',
 bolt:'M14 2 4 14h7l-1 8 10-13h-7z',save:'M4 3h12l5 5v12q0 1-1 1H4q-1 0-1-1V4q0-1 1-1ZM8 3v6h8V3M7 21v-8h10v8',
 refresh:'M20 5v6h-6m6-1a8.6 8.6 0 1 0 0 6',close:'M6 6l12 12M18 6 6 18',check:'m4 12 5 5L20 6',
 min:'M12 4v16m-6-6 6 6 6-6',max:'M12 20V4m-6 6 6-6 6 6',mean:'M6 4h12M7 9l10 11M17 9 7 20',
 span:'M5 4h14M5 20h14M12 7v10M9 9l3-3 3 3m-6 6 3 3 3-3',sigma:'M19 6V4H5l8 8-8 8h14v-2',
 edit:'M4 16 16 4q2-2 4 0t0 4L8 20l-5 1ZM14 6l4 4',trash:'M3 6h18M6 6l1 15h10l1-15M9 6V3h6v3m-5 4v7m4-7v7',
 table:'M3 4h18v16H3zM3 9h18M3 14h18M10 9v11',photo:'M3 4h18v16H3zM3 17l6-6 4 4 3-3 5 5M16 8h.1',
 radio:'M9 9a4 4 0 0 0 0 6m6-6a4 4 0 0 1 0 6M6 5a9.5 9.5 0 0 0 0 14M18 5a9.5 9.5 0 0 1 0 14M12 12h.1',
 file:'M5 3h10l4 4v14H5zM14 3v5h5M9 12h6m-6 4h6'
};
const icon=k=>'<svg class="ico'+(k==='down'?' down':'')+'" viewBox="0 0 24 24" aria-hidden="true"><path d="'+paths[k]+'"/></svg>';
$$('[data-icon]').forEach(el=>el.innerHTML=icon(el.dataset.icon));
const esc=v=>String(v??'').replace(/[<>&"']/g,x=>({'<':'&lt;','>':'&gt;','&':'&amp;','"':'&quot;',"'":'&#39;'})[x]);
function html(id,content) {const el=$(id);if(el._html!==content){el.innerHTML=content;el._html=content;}}
function txt(id,content) {const el=$(id);if(el.textContent!==String(content)) el.textContent=content;}
function show(id,on=true) {$(id).hidden=!on;}
const safeText=x=>x==null||x===''?'—':x;
const dot='<span class="dot"></span>';
const pairs=fields=>fields.map(([name,value])=>'<dt>'+esc(name)+'</dt><dd>'+esc(safeText(value))+'</dd>').join('');
const shortNum=(val,unit)=>quantity(val,unit,4);
const phaseLabel={READY:'Ready',SEEK:'Searching',ARMED:'Armed',ACTIVE:'Active',DONE:'Completed',STOP:'Stop'};
const calLabel={working:'Working',factory:'Backup',user:'Custom',nominal:'Nominal'};
const divLabel=i=>{const t=ST2.divUs[i];return (t>=1000?t/1000:t)+' '+tr(t>=1000?'ms/div':'µs/div');};
const triggerLabel=i=>tr(['Free run','Rising edge','Falling edge'][i]);
const statusLabel={OK:'OK',OPEN:'OPEN',LIMIT:'OL',MEM:'MEM',ADJ:'ADJ',BUSY:'Waiting'};
const guardText=r=>tr('External voltage')+' · '+[r.guard_a,r.guard_b,r.guard_c].slice(r.guard_a?0:r.guard_b?1:2)
  .map(v=>number(v,5)).join(' → ')+' '+tr('mV')+' · '+tr('Threshold')+' '+r.guard_mV+' '+tr('mV');
const statusOf=r=>r.guard_mV?'DC · HOLD':r.sleep?tr('Sleep'):r.hold?'HOLD':tr(statusLabel[r.status])||r.status;
function sprite(r) {
  const part=$('part'),ctx=part.getContext('2d'),mode=currentMode(r);
  const orient=r.detected==='D' && finite(r.value) && (r.reverse===0)!==!!r.tips_right;
  const key=mode+orient+r.tips_right;
  if(part.dataset.part===key) return;
  part.dataset.part=key;
  ctx.clearRect(0,0,36,34);
  const diode=mode==='D';
  if(!['L','R','C','D'].includes(mode)) {
    ctx.strokeStyle='#53e2ea';ctx.lineWidth=2;ctx.beginPath();
    ctx.moveTo(2,17);ctx.lineTo(10,17);ctx.lineTo(14,5);ctx.lineTo(21,29);ctx.lineTo(25,17);ctx.lineTo(34,17);ctx.stroke();return;
  }
  const bytes=atob(diode?sprites.diode_rows:sprites['tile_'+mode.toLowerCase()]);
  const rows=atob(sprites.diode_index),w=diode?22:36;
  for(let y=0;y<34;y++) for(let x=0;x<w;x++) {
    const row=diode?rows.charCodeAt(y+(orient?34:0)):y;
    const c=(bytes.charCodeAt(row*w/2+(x>>1))>>((x%2)*4))&15;
    if(!c) continue;
    const p=sprites.palette[c];
    ctx.fillStyle='rgb('+[(p>>11)*255/31,((p>>5)&63)*255/63,(p&31)*255/31].join(',')+')';
    ctx.fillRect(diode?7+(r.tips_right?w-1-x:x):x,y,1,1);
  }
}
function drawMeter(r) {
  const missing=state.type==='shared' && state.focus===null && state.stale;
  const mode=currentMode(r),valid=!missing && finite(r.value) && measuredPages.includes(r.page) && !r.sleep;
  txt('metric',measuredPages.includes(r.page)?labelOf(r):tr('Screen ')+r.page);
  const status=missing?tr('No signal'):statusOf(r);
  const h1=valid && r.page==='LCR' && r.mode==='R' && has(r,'EST');
  const method=has(r,'VL_ACTIVE')?'VL':h1?'H1':'';
  const badge=method?'<span class="flag">'+method+'</span>':'';
  html('quality',badge+dot+esc(status));
  $('quality').className=status==='OK'?'':'warn';
  sprite(r);
  const u=scaleFor(r.value,modeUnit(r));
  const digits=mode==='D'?3:5;
  let v=valid?number(r.value/u.scale,digits,true):'—';
  if(valid && mode==='D' && u.scale===1) v=r.value.toFixed(3).replace('.',decimal());
  writeDigits(v,valid?u.unit:'');
  const info=[r.zero?'ZERO':'',...['PARALLEL','CONT','FALLBACK','LOW','EST','SBD','BEEP'].filter(k=>has(r,k) && !(h1 && k==='EST'))];
  if(r.v_filter_off)info.push('V FILTER OFF · RAW');
  if(r.page==='SCOPE')info.push(tr('Window mean')+(r.scope_flags&1?' · CLIP':''));
  if(r.guard_mV)info.push(tr('External voltage'));
  if(r.mode==='AUTO' && mode!=='AUTO') info.push('AUTO → '+mode);
  if(has(r,'STALE')) info.push(tr('No recent result'));
  if(r.page==='SORTING' && valid && r.nominal) {
    const dev=(r.value/r.nominal-1)*100;
    const decision=['WAIT','PASS','FAIL'].find(state=>has(r,'SORT_'+state));
    // Older captures carry the deviation only. Avoid inventing a counted verdict.
    info.push([decision,number(dev,3)+' %'].filter(Boolean).join(' · '));
  }
  if(r.phase) info.push(tr(phaseLabel[r.phase])||r.phase,r.event_type);
  if(r.page==='TREND' && finite(r.trigger_age_ms)) info.push(tr('Event ')+number(r.trigger_age_ms)+tr(' ms ago'));
  const states=info.filter(Boolean).join(' · ');
  txt('states',states);show('states',!!states);
  let aux;
  if(r.guard_mV) aux=[[tr('Last sample'),number(r.guard_c,5)+' '+tr('mV')],[tr('Threshold'),r.guard_mV+' '+tr('mV')]];
  else if(r.page==='SORTING') aux=[[tr('Nom.'),shortNum(r.nominal,r.unit)],[tr('Tolerance'),'±'+number(r.tolerance_pct)+' %'],[tr('Total'),r.count],[tr('Frequency'),shortNum(r.frequency_Hz,'Hz')]];
  else if(r.phase) aux=[[tr('Events'),r.events],[tr('Time'),r.single_step?'1 STEP':shortNum(r.event_ms,'ms')],
    [r.page==='CONTACT'?tr('Baseline'):tr('Min.'),shortNum(r.minimum,modeUnit(r))],[tr('Max.'),r.open_seen?'OPEN':shortNum(r.maximum,modeUnit(r))]];
  else if(mode==='D') {
    const side=valid && r.reverse!=null?((r.reverse===0)!==!!r.tips_right?tr('Top'):tr('Bottom')):'—';
    aux=[['IF',valid?shortNum(r.IF_A,'A'):'—','IF_A'],['IR',valid?shortNum(r.IR_A,'A'):'—','IR_A'],
      ['VR',valid?shortNum(r.VR_V,'V'):'—','VR_V'],[tr('Cathode'),side]];
  } else if(mode==='V') {
    aux=[[tr('Min.'),shortNum(r.minimum,'V')],[tr('Max.'),shortNum(r.maximum,'V')]];
    if(r.page==='TREND') aux.push([tr('Raw'),valid?shortNum(r.raw_V,'V'):'—','raw_V'],[tr('Window'),r.trend_s+tr(' s')]);
  } else aux=['R_ohm','X_ohm','Z_ohm','Q','D','angle'].map(k=>{
    const ch=channel(k,r);
    return [ch.name,valid?shortNum(valueOf(r,k),ch.unit):'—',k];
  });
  const selected=plot.choose(r);
  html('aux',aux.map(([key,val,id])=>'<div class="'+(id&&id===selected[1]?.key?'secondary':id===selected[0]?.key?'first':'')+'">'+
    esc(key)+(id?'<small title="'+esc(tr(chNames[id][2]))+'">'+esc(tr(chNames[id][2]))+'</small>':'')+'<b>'+esc(safeText(val))+'</b></div>').join(''));
  txt('pageCode',r.page===r.mode?r.page:r.page+' · '+r.mode);
  const fields=[];
  if(finite(r.frequency_Hz)) fields.push([tr('Frequency'),shortNum(r.frequency_Hz,'Hz')]);
  if(finite(r.level_V)) fields.push([tr('Level'),shortNum(r.level_V,'V')]);
  if(mode==='L') fields.push([tr('Method'),[r.method,r.algorithm].filter(Boolean).join(' · ')]);
  if(r.page==='SCOPE')fields.push([tr('Sample rate'),quantity(r.scope_Hz,'Hz')],[tr('Gain'),'×'+r.scope_gain],
    [tr('Timebase'),divLabel(r.scope_div)],[tr('Trigger'),triggerLabel(r.scope_trigger)]);
  if(r.v_filter_off)fields.push(['V FILTER',tr('OFF · up to 50 Hz')]);
  if(r.page==='TREND') fields.push([tr('Trace'),r.trace],[tr('Scale'),r.y_scale],[tr('Watch'),r.watch]);
  if(mode==='D') fields.push([tr('Mode'),has(r,'CONT')?tr('Continuity'):tr('Pulsed')]);
  fields.push([tr('Speed'),tr(r.speed)],[tr('Calibration'),tr(calLabel[r.calibration])||r.calibration]);
  html('params',pairs(fields));
}
function drawPlot(s,r) {
  const o=plot.opts;
  show('sweepHz',r.page==='SWEEP');
  const g=plot.render(s,r,state.focus!=null);
  if(!g) return;
  const [a,b]=g.axes;
  const ref=o.reference;
  $('reference').setAttribute('aria-pressed',String(!!ref));
  $('reference').title=tr(ref?'Edit reference':'Compare with reference');
  $('reference').setAttribute('aria-label',$('reference').title);
  show('referenceRead',!!ref);
  if(ref) {
    const last=r.page==='SWEEP'?sweepAt(s,r).find(x=>x.frequency_Hz===o.sweepHz):r;
    const val=last && finite(last.value)?valueOf(last,a.ch.key):null;
    const delta=finite(val)?val-ref.base:null;
    const pct=ref.base!==0 && finite(delta)?delta/Math.abs(ref.base)*100:null;
    const bound=ref.tolerance;
    const pass=bound!=null && finite(pct)?Math.abs(pct)<=bound:null;
    const text=tr('Reference ')+a.ch.name+' '+quantity(ref.base,a.ch.unit,6)+(bound!=null?' ±'+number(bound)+' %':'');
    html('referenceValues','<span>'+esc(text)+'</span><span>Δ '+esc(quantity(delta,a.ch.unit,5))+
      (finite(pct)?' ('+esc(number(pct,4))+' %)':'')+'</span>'+
      (pass==null?'':pass?'<strong>'+tr('Within tolerance')+'</strong>':'<strong class="fail">'+tr('Outside tolerance')+'</strong>'));
  }
  document.querySelector('[data-window="2"]').hidden=!(r?.v_filter_off || r?.trend_s===2);
  $$('[data-window]').forEach(el=>el.setAttribute('aria-pressed',String(!o.zoom && +el.dataset.window===o.seconds)));
  $('cursors').setAttribute('aria-pressed',String(!!o.cursors.length));
  $('cursors').title=tr(o.cursors.length?'Hide cursors (C)':'Drag A and B to compare two readings (C)');
  $('cursors').setAttribute('aria-label',$('cursors').title);
  show('readCursors',!!o.cursors.length);
  html('cursorValues',plot.cursorRead().map(t=>'<span>'+esc(t)+'</span>').join(''));
  for(const [id,axis] of [['channelA',a],['channelB',b]]) {
    const item=axis?.ch;
    $(id).classList.toggle('off',!item);
    $(id).title=item?.label||tr('Add second channel');
    const sym=item?item.name+(axis.unit?', '+axis.unit:''):tr('Channel 2');
    html(id,'<i class="swatch"></i><b>'+esc(sym)+'</b>'+icon('down'));
  }
  const live=state.focus==null && !state.stale && !state.inCal;
  $('plotState').className=live?'live':'';
  const count='<span class="amount" title="'+tr('New samples on the first channel')+'">N = '+a.s.n+'</span>';
  html('plotState',o.zoom?'<button id="unzoom">'+tr('Reset zoom')+'</button>':count+(live?dot+'<span class="liveText">'+tr('Live')+'</span>':state.play?tr('Playback'):state.focus!=null?tr('Pause'):tr('No signal')));
  const items=[['min',tr('Minimum')],['max',tr('Maximum')],['mean',tr('Mean')],['span',tr('Span')],['sigma',tr('Sigma')]];
  $('summary').title=tr('Channel ')+a.ch.name+' · '+a.s.n+tr(' new samples in the visible series. Sigma is the population standard deviation.');
  html('summary',items.map(([k,label])=>{
    const val=a.s[k],v=finite(val)?number(val/a.scale,5):'—';
    return '<div><span>'+icon(k)+label+'</span><b>'+esc(v)+'</b> <small>'+esc(finite(val)?a.unit:'')+'</small></div>';
  }).join(''));
}
function drawControls(s,r) {
  const shared=state.type==='shared',live=state.type==='usb'||shared,demo=state.type==='demo',file=state.type==='file',recording=!!state.rec;
  $('connect').disabled=state.opening;
  $('connect').classList.toggle('connected',live&&!shared);
  const usbLabel=scopeDemo?tr('Demo modes'):shared?tr('Session markers'):state.opening?tr('Connecting…'):live?tr('Disconnect USB'):knownDevice?tr('Reconnect'):tr('Connect USB');
  html('connect',icon(scopeDemo?'down':shared?'mark':'usb')+'<span>'+usbLabel+'</span>');
  $('connect').title=knownDevice&&!live?tr('Reconnect VlasovLab ST2'):usbLabel;
  $('connect').setAttribute('aria-label',$('connect').title);
  const source=demo?tr('Demo'):shared?'AI Mode':live?'USB':file?s.origin==='demo'?tr('Demo · saved'):s.origin==='ai'?'AI Mode':tr('Archive'):tr('Offline');
  html('source','<span class="chip '+(live&&!state.stale?'live':demo?'':'file')+'">'+dot+source+'</span><span class="title">'+esc(s.title)+'</span>'+icon('down'));
  $('source').title=source+' · '+s.title;
  const pos=state.focus??s.rows.length-1,elapsed=r?.t||0;
  $('timer').lastElementChild.textContent=clock(elapsed,0,true);
  const d=pos>=2?s.rows[Math.max(0,pos-20)]:null;
  const rate=d && elapsed>d.t?1000*(pos-d.i)/(elapsed-d.t):null;
  $('rate').lastElementChild.textContent=rate && !state.stale?number(rate,3)+tr(' Hz'):'—';
  const rail=r?.battery_mV?(r.battery_mV/1000).toFixed(2).replace('.',decimal())+tr(' V'):'—';
  $('power').lastElementChild.textContent=r?.external?(r.charging?tr('CHG'):tr('Ext.')):rail;
  $('power').title=r?.external?
    (r.charging?tr('Charging battery'):tr('External power, charge complete'))+' · PA0 ×2 ≈ '+rail:
    tr('Battery estimate from PA0');
  $('record').disabled=!recording && ((!demo&&!live) || !s.last || state.inCal || state.stale);
  $('record').classList.toggle('active',recording);
  const rec=state.rec;
  $('record').lastElementChild.textContent=rec?rec.stopping?tr('Saving…'):tr('Stop ')+clock(Math.max(0,s.last.t-(s.rows[rec.from]?.t||s.last.t))):tr('Record');
  if(rec?.stopping) $('record').disabled=true;
  $('record').title=recording?tr('Stop and save recording (R)'):tr('Start recording (R)');
  $('record').setAttribute('aria-label',$('record').title);
  const running=state.play || state.focus==null;
  $('pause').setAttribute('aria-pressed',String(!running));
  html('pause',icon(running?'pause':'play')+'<span>'+(running?tr('Pause'):file||!live&&!demo?tr('Play'):tr('Live view'))+'</span>');
  $('pause').title=$('pause').textContent+' ('+tr('Space')+')';
  $('pause').setAttribute('aria-label',$('pause').title);
  show('timeline',state.focus!=null && !!r);
  if(state.focus!=null && r) {
    $('scrub').max=s.rows.length-1;$('scrub').value=pos;
    txt('position',clock(elapsed,3));txt('duration',clock(s.last.t,1));
    $('previous').disabled=pos<=0;$('beginning').disabled=pos<=0;$('next').disabled=pos>=s.rows.length-1;
    show('speed',file||state.type==='closed');
  }
  for(const k of ['pause','mark','export','save']) $(k).disabled=!r;
  txt('footerText',s.origin==='demo'?tr('Simulated data'):shared?'AI Mode':live?'USB HID · ST2B':file?tr('Recording playback'):tr('Device disconnected'));
}

function sweepAt(s,r) {
  const found=new Map();
  for(let i=r.i;i>=0;i--) {
    const row=s.rows[i];
    if(row.page!=='SWEEP'||row.mode!==r.mode||row.level_V!==r.level_V||row.calibration!==r.calibration || row.method!==r.method) break;
    if(found.has(row.frequency_Hz)) break;
    found.set(row.frequency_Hz,row);
    if(row.cut) break;
  }
  return ST2.frequencies.map(hz=>found.get(hz)).filter(Boolean);
}
function drawJournal(s,r) {
  const tab=state.table, t=tab==='rows', filter=$('filter').value;
  let total=0,getEntry;
  const n=s.rows.length;
  const indices=filter==='all'?null:filter==='fresh'?s.fresh:state.filterList;
  if(t && filter!=='all' && filter!=='fresh') {
    for(let i=state.checked;i<n;i++) if(filter==='hold'?s.rows[i].hold:!finite(s.rows[i].value)) indices.push(i);
    state.checked=n;
  }
  const opts={rows:n,events:s.events.length,notes:s.notes.length};
  $$('[data-table]').forEach(el=>{
    const key=el.dataset.table;
    if(key==='sweep') el.hidden=r?.page!=='SWEEP';
    else el.querySelector('span').textContent=opts[key];
    if(tab===key) el.setAttribute('aria-current','page');else el.removeAttribute('aria-current');
  });
  show('filter',t);
  show('markHere',tab==='notes' && !$('journalBody').hidden);
  $('markHere').disabled=!r;
  if($('journalBody').hidden) return;
  const special=tab==='notes'||tab==='events';
  if(special) {
    total=s[tab].length;
    getEntry=j=>{const m=s[tab][total-j-1];return tab==='notes'?{row:s.rows[m],label:s.rows[m].note}:{row:s.rows[m.i],label:typeof m.label==='function'?m.label():m.label};};
  } else if(tab==='sweep') {
    const rows=sweepAt(s,r);total=rows.length;getEntry=j=>({row:rows[j]});
  } else {
    total=indices?indices.length:n;
    getEntry=j=>({row:s.rows[indices?indices[total-1-j]:total-1-j]});
  }
  const size=25;
  state.page=Math.max(0,Math.min(state.page,Math.ceil(total/size)-1));
  const start=state.page*size,end=Math.min(start+size,total);
  const entries=Array.from({length:end-start},(_,i)=>getEntry(start+i));
  const diode=entries.some(e=>e.row.detected==='D');
  const ac=entries.some(e=>['R','L','C'].includes(e.row.detected));
  const volt=entries.some(e=>e.row.detected==='V');
  const columns=[[tr('Time'),x=>clock(x.t,3),'mono']];
  if(special) columns.push([tab==='notes'?tr('Marker'):tr('Event'),(_,label)=>label,'wide']);
  columns.push([tr('Mode'),x=>x.page==='LCR'?x.mode:x.page],[tr('Value'),x=>quantity(x.value,modeUnit(x),5),'a mono']);
  if(ac) columns.push(['R',x=>shortNum(x.R_ohm,'ohm'),'mono'],['X',x=>shortNum(x.X_ohm,'ohm'),'mono'],
    ['|Z|',x=>shortNum(x.Z_ohm,'ohm'),'mono'],['Q',x=>number(x.Q),'mono']);
  if(diode) columns.push(['IF',x=>shortNum(x.IF_A,'A')],['IR',x=>shortNum(x.IR_A,'A')],['VR',x=>shortNum(x.VR_V,'V')]);
  if(volt) columns.push([tr('Raw voltage'),x=>shortNum(x.raw_V,'V')]);
  if(ac||diode) columns.push([tr('Frequency'),x=>shortNum(x.frequency_Hz,'Hz')],[tr('Level'),x=>shortNum(x.level_V,'V')]);
  if(ac) columns.push([tr('Algorithm'),x=>x.algorithm||'—']);
  if(entries.some(e=>e.row.phase)) columns.push([tr('Phase'),x=>x.phase],[tr('Events'),x=>x.events],[tr('Event time'),x=>x.single_step?'1 STEP':shortNum(x.event_ms,'ms')]);
  const head='<tr>'+columns.map(([label])=>'<th>'+label+'</th>').join('')+'<th>'+tr('Status')+'</th><th aria-label="'+tr('Marker')+'"></th></tr>';
  const content=entries.map(({row:x,label})=>{
    const chosen=state.focus===x.i?'chosen':'';
    const cells=columns.map(([,fn,cl])=>'<td class="'+(cl||'')+'">'+esc(fn(x,label))+'</td>').join('');
    return '<tr data-index="'+x.i+'" class="'+chosen+'" tabindex="0">'+cells+
      '<td class="'+(x.fresh?'good':x.status==='OK'&&!x.hold?'muted':'warn')+'">'+dot+esc(x.fresh?statusOf(x):x.status==='OK'&&!x.hold?tr('Repeat'):statusOf(x))+'</td>'+
      '<td><button class="icon subtle" data-mark="'+x.i+'" title="'+esc(x.note||tr('Add marker'))+'" aria-label="'+ tr('Marker ')+clock(x.t,3)+'">'+icon(x.note?'edit':'mark')+'</button></td></tr>';
  }).join('');
  const table=$('readings');
  if (state.head!==head) {table.tHead.innerHTML=head;state.head=head;}
  if (state.content!==content) {
    const focused=document.activeElement?.closest('tr[data-index]')?.dataset.index;
    table.tBodies[0].innerHTML=content;state.content=content;
    if(focused) table.querySelector('[data-index="'+focused+'"]')?.focus({preventScroll:true});
  }
  show('readings',!!total);show('blank',!total);show('paging',total>size);
  txt('blank',tab==='notes'?tr('Click Marker or press M to mark a sample.'):tab==='events'?tr('Mode changes, gaps and device events will appear here.'):tr('No matching packets.'));
  txt('range',(start+1)+'–'+end+tr(' of ')+total);
  $('newer').disabled=!start;$('older').disabled=end===total;$('firstPage').disabled=!start;
}
function drawDiagnostics(s,r) {
  const shared=state.type==='shared',live=state.type==='usb',demo=s.origin==='demo';
  const d=live && state.diag?.diag_ms!=null && state.focus==null?state.diag:r||{};
  $('feature').disabled=!live || !!state.rec || state.pending || Date.now()-state.lastFeature<3200;
  txt('diagSource',demo?tr('Simulated data'):shared?'AI Mode':live?'VlasovLab ST2 · USB HID':tr('Session data'));
  txt('diagInfo',shared?tr('Live diagnostics from the AI recorder.'):state.featureMessage?.() || (live?tr('Read the ADC window and three motion axes once. Diagnostics update automatically during recording.'):tr('Showing data from the selected packet. Connect the meter for live data.')));
  const opt=x=>x==null?'—':x?tr('Yes'):tr('No');
  const adc=(k)=>d[k+'_min']==null?'—':d[k+'_min']+' … '+d[k+'_max']+(d['clip_'+k]?' · '+tr('ADC clip'):'');
  const groups=[
    [tr('USB and power'),[
      [tr('Packet'),r?.seq],[tr('Device time'),r?clock(r.ms,3,true):'—'],[tr('Session packets'),s.rows.length],
      [tr('Receive errors'),live?state.errors:'—'],[tr('Supply · PA0 ×2'),r?.battery_mV?quantity(r.battery_mV/1000,'V'):'—'],
      [tr('External power'),opt(r?.external)],[tr('Charging'),opt(r?.charging)],[tr('USB host'),opt(r?.usb_host)],[tr('Sleep'),opt(r?.sleep)],[tr('Display off'),opt(r?.screen_off)]
    ]],
    [tr('Measurement'),[
      [tr('Page'),r?.page],[tr('Selected / detected'),r?r.mode+' / '+r.detected:'—'],[tr('Status'),r?statusOf(r):'—'],[tr('Count'),r?.count],
      ...(r?.guard_mV?[[tr('External voltage'),number(r.guard_c,5)+' '+tr('mV')],[tr('Threshold'),r.guard_mV+' '+tr('mV')],['PA2',number(r.guard_ref,6)]]:[]),
      [r?.page==='CONTACT'?tr('Baseline'):tr('Meter minimum'),shortNum(r?.minimum,r?.unit)],[tr('Meter maximum'),shortNum(r?.maximum,r?.unit)],
      ['ZERO',opt(r?.zero)],[tr('Tips on right'),opt(r?.tips_right)],[tr('Reverse'),r?.reverse],[tr('Flags'),r?.flags?.replaceAll('|',' · ')],
      ...(r?.page==='TREND'?[[tr('Cursor'),quantity(r.cursor_ms,'ms')],[tr('Time since event'),quantity(r.trigger_age_ms,'ms')]]:[])
    ]],
    [tr('Signal path and motion'),[
      [tr('Diagnostics'),finite(d.diag_ms)?clock(d.diag_ms,3,true):'—'],[tr('ADC window'),finite(d.adc_ms)?clock(d.adc_ms,3,true):'—'],
      [tr('Window mode'),d.adc_mode?[d.adc_mode,shortNum(d.adc_Hz,'Hz'),shortNum(d.adc_level_V,'V')].join(' · '):'—'],
      [tr('Reference'),shortNum(d.range_ohm,'ohm')],[tr('U / I gain'),d.gain_U!=null?'×'+d.gain_U+' / ×'+d.gain_I:'—'],
      [tr('U codes'),adc('U')],[tr('I codes'),adc('I')],[tr('Missed'),d.missed],[tr('Retries'),d.range_retries],
      [tr('LCD errors'),d.lcd_errors===31?'31+':d.lcd_errors],
      [tr('Sensor'),d.accel_addr],['X / Y / Z',d.accel_valid?[d.accel_x,d.accel_y,d.accel_z].join(' / '):'—']
    ]]
  ];
  html('system',groups.map(([label,fields])=>'<section><h3>'+label+'</h3><dl>'+pairs(fields)+'</dl></section>').join(''));
  const rx=state.rx;
  txt('calState',rx.done?'CRC-32 · 2/2':rx.progress+tr(' / 76 · Errors ')+rx.errors);
  show('calActions',!!rx.done);
  if(rx.done) {
    const {matches,tables}=rx.done;
    const match=[tr('neither table'),tr('the backup table'),tr('the working table'),tr('both tables')][+matches[0]+2*matches[1]];
    let diff=0;
    for(let i=0;i<968;i+=4) if(tables[0].subarray(i,i+4).some((b,j)=>b!==tables[1][i+j])) diff++;
    txt('calInfo',tr('RAM matches ')+match+tr('. Entries that differ — ')+diff+tr(' of 242.'));
  }
}
