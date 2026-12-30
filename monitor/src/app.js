const translateUI=bindLabels();
let demoEpoch=0, demoIndex=0, refreshTick=0, toastTimer, menuTarget, recordChain=Promise.resolve();
const state={
  type:'demo',example:'L',session:null,focus:null,tab:'monitor',table:'rows',page:0,checked:0,filterList:[],
  play:false,rec:null,device:null,opening:false,errors:0,stale:false,warning:null,lastPacket:0,rx:new ST2.Calibration(),
  diag:null,lastFeature:0,pending:false,featureMessage:null,featureDelay:340,breakNext:false,inCal:false,unsaved:false
};
const current=()=>state.session.rows[state.focus??(state.session.rows.length-1)];
const liveMode=()=>['usb','demo','shared'].includes(state.type);
function toast(msg,error=false) {
  txt('toast',msg);$('toast').className=error?'error':'';
  show('toast');clearTimeout(toastTimer);
  toastTimer=setTimeout(()=>show('toast',false),error?7000:3300);
}
function warn(e) {toast(e.message||String(e),true);}
function dialog(title,content,submit,done=tr('Done'),danger=false) {
  txt('dialogTitle',title);$('dialogBody').innerHTML=content;
  txt('ok',done);$('ok').className=danger?'primary danger':'primary';
  show('cancel',!!submit);
  $('form').onsubmit=e=>{
    e.preventDefault();
    const data=new FormData(e.target);
    if(submit && submit(data)===false) return;
    $('dialog').close();
  };
  $('dialog').showModal();
  const field=$('dialogBody').querySelector('input:not([type=checkbox])');
  if(field) {field.focus();field.select();}
}
$('cancel').onclick=$('close').onclick=()=>$('dialog').close();
const nativeMenu=typeof $('menu').showPopover==='function';
const menuVisible=()=>nativeMenu?$('menu').matches(':popover-open'):!$('menu').hidden;
function closeMenu() {
  if(!menuVisible())return;
  if(nativeMenu)$('menu').hidePopover();
  else $('menu').hidden=true;
  menuTarget?.setAttribute('aria-expanded','false');
}
if(!nativeMenu){
  $('menu').removeAttribute('popover');
  $('menu').hidden=true;
  document.addEventListener('pointerdown',e=>{
    if(!$('menu').contains(e.target))closeMenu();
  });
  document.addEventListener('focusin',e=>{
    if(!$('menu').contains(e.target) && e.target!==menuTarget)closeMenu();
  });
}
function menu(button,items) {
  const box=$('menu');
  closeMenu();
  menuTarget=button;
  box.innerHTML=items.map((item,i)=>typeof item==='string'?item?'<div class="groupLabel">'+esc(item)+'</div>':'<hr>':
    '<button role="'+(item[3]!=null?'menuitemradio':'menuitem')+'" '+(item[3]!=null?'aria-checked="'+!!item[3]+'"':'')+
    ' data-item="'+i+'">'+(item[1]?icon(item[1]):'')+esc(item[0])+(item[3]?icon('check'):'')+'</button>').join('');
  button.setAttribute('aria-expanded','true');
  box.onbeforetoggle=e=>{if(e.newState==='closed')button.setAttribute('aria-expanded','false');};
  if(nativeMenu)box.showPopover();else box.hidden=false;
  const r=button.getBoundingClientRect();
  box.style.left=Math.max(8,Math.min(innerWidth-box.offsetWidth-9,r.left))+'px';
  box.style.top=Math.max(8,Math.min(innerHeight-box.offsetHeight-9,r.bottom+6))+'px';
  box.querySelector('button').focus({preventScroll:true});
  box.onclick=e=>{
    const el=e.target.closest('button');
    if(!el) return;
    closeMenu();
    button.focus({preventScroll:true});
    items[el.dataset.item][2]();
  };
  box.onkeydown=e=>{
    if(e.key==='Escape'){e.preventDefault();e.stopPropagation();closeMenu();button.focus({preventScroll:true});return;}
    if(!['ArrowUp','ArrowDown'].includes(e.key))return;
    e.preventDefault();
    const buttons=[...box.querySelectorAll('button')];
    buttons[(buttons.indexOf(document.activeElement)+(e.key==='ArrowDown'?1:-1)+buttons.length)%buttons.length].focus();
  };
}
function refresh() {
  const s=state.session, r=current();
  if(!s) return;
  drawControls(s,r);
  drawSharedView(s);
  if(!$('scope').hidden)return;
  const notices=[state.warning?.()];
  const guard=liveMode() && s.last?.guard_mV?s.last:r;
  if(guard?.guard_mV)notices.push(guardText(guard));
  if(state.inCal) notices.push(state.rx.done?tr('Both tables received. Download them in Diagnostics and exit CAL TX on the meter.'):tr('Receiving CAL TX. See Diagnostics for progress.'));
  else if(state.stale && state.type!=='shared') notices.push(tr('No packets for over 4 seconds. Showing the last reading. Check USB and the measurement mode.'));
  if(state.rec && state.featureMessage) notices.push(state.featureMessage());
  txt('warning',notices.filter(Boolean).join('\n'));show('warning',!!$('warning').textContent);
  if(state.tab==='monitor') {
    if(r) {
      const selected=r.page==='SWEEP'?sweepAt(s,r).find(x=>x.frequency_Hz===plot.opts.sweepHz):null;
      drawMeter(selected||r);drawPlot(s,r);
      if(state.prevPage!=='SWEEP' && r.page==='SWEEP') resetTable('sweep');
      state.prevPage=r.page;
      if(state.table==='sweep' && r.page!=='SWEEP') resetTable();
      drawJournal(s,r);
    } else {
      writeDigits('—');txt('metric',tr('Waiting for device'));txt('quality','USB');
      for(const id of ['aux','params','pageCode','states','channelA','channelB','summary','plotState']) html(id,'');
      for(const id of ['sweepHz','readCursors','referenceRead','tooltip']) show(id,false);
      $('part').getContext('2d').clearRect(0,0,36,34);delete $('part').dataset.part;
      $('plot').getContext('2d').clearRect(0,0,1e5,1e5);
      drawJournal(s,null);
    }
  } else if(state.tab==='diagnostics') drawDiagnostics(s,r);
}
function schedule() {
  if(!refreshTick) refreshTick=requestAnimationFrame(()=>{refreshTick=0;refresh();});
}
function go(name) {
  state.tab=name;
  miami.update(name);
  $$('[data-nav]').forEach(el=>{
    const on=el.dataset.nav===name;
    if(on) el.setAttribute('aria-current','page');else el.removeAttribute('aria-current');
    show(el.dataset.nav,on);
  });
  refresh();
  if(name==='history') listArchive();
}
function resetTable(mode='rows') {
  Object.assign(state,{page:0,checked:0,filterList:[],table:mode});
}
function startSession(session,type,rx=new ST2.Calibration()) {
  stopPlay();
  Object.assign(state,{type,session,focus:type==='file'?(session.fresh.at(-1)??session.rows.length-1):null,prevPage:null,
    rx,errors:0,stale:false,warning:null,inCal:false,lastPacket:Date.now(),diag:null,lastFeature:0,pending:false,
    featureDelay:340,featureMessage:null,breakNext:false,unsaved:false,unsavedEdits:false});
  resetTable();$('filter').value='all';
  plot.reset();go('monitor');
}
function startDemo(key) {
  state.example=key;
  demoIndex=0;demoEpoch=Date.now()-60000;
  const s=new Session(tr(examples[key]),'demo');s.start=localISO(new Date(demoEpoch));
  let lo=Infinity,hi=-Infinity;
  for(;demoIndex<=600;demoIndex++) {
    const row=example(key,demoIndex);
    if(finite(row.value) && !row.phase && row.page!=='SWEEP') {
      row.minimum=lo=Math.min(lo,row.value);row.maximum=hi=Math.max(hi,row.value);
    }
    s.add(row);
  }
  startSession(s,'demo');
  if(key==='SWEEP') {resetTable('sweep');refresh();}
}
function append(r) {
  const s=state.session;
  if(s.rows.length>=limit) {
    if(state.rec) stopRecording();
    if(state.device) detach();
    state.type='closed';state.focus=s.last.i;
    state.warning=()=>tr('Session limit reached at 120,000 packets. Save or export this session, then start a new one.');
    schedule();return;
  }
  if(state.type==='demo' && finite(r.value) && !r.phase && r.page!=='SWEEP') {
    r.minimum=Math.min(s.last?.minimum??Infinity,r.value);
    r.maximum=Math.max(s.last?.maximum??-Infinity,r.value);
  }
  s.add(r,state.breakNext);
  state.breakNext=false;
  if(state.type==='usb' && !state.rec) state.unsaved=true;
  if(state.rec && !state.rec.stopping && s.rows.length-state.rec.lastFlush>=20) flushRecording();
  if(state.focus===null || state.rec || state.tab==='diagnostics') schedule();
}
function canChange() {
  if(state.rec) {toast(tr('Stop recording first.'),true);return false;}
  if(state.opening) return false;
  return !state.unsaved || confirm(tr('The current session contains unsaved data. Close it and switch sources?'));
}
// The display cursor and a manual recording are independent of AI archiving.
function sharedLink(link,timeouts=0){
  if(link==='feature' && timeouts>=2)return tr('USB responds · ST2B timeout')+' ×'+timeouts+' · '+tr('Reconnect USB');
  return tr(({feature:'USB responds · waiting for ST2B',cal:'CAL TX · measurements suspended',
    live:'USB live'})[link]||'Waiting for USB');
}
function sharedLost(){
  return tr('AI server unavailable. Reconnecting…')+' '+tr('Open the current session with ST2-AI.cmd.');
}
function drawRecording(view){
  const active=view && state.type==='shared' && typeof view.paused==='boolean';
  for(const id of ['sharedSave','scopeSave']){
    const b=$(id);
    if(view?.next){
      b.hidden=false;
      b.disabled=false;
      b.classList.remove('paused');
      b.title=tr('Open new AI session');
      txt(id,b.title);
      continue;
    }
    b.hidden=!active;
    if(!active)continue;
    b.disabled=!!view.saving || view.lost;
    b.classList.toggle('paused',view.paused);
    txt(id,tr(view.paused?'Resume AI recording':'Pause AI recording'));
    b.title=tr('Only the AI archives pause. Live display and manual recording continue.');
  }
}
async function changeRecording(){
  const view=state.session?.shared;
  if(view?.next)return window.open(view.next,'_blank','noopener');
  if(state.type!=='shared'||view?.saving||typeof view?.paused!=='boolean')return;
  view.saving=true;
  drawRecording(view);
  try{
    const reply=await fetch(view.paused?'resume':'pause',{method:'POST',
      headers:{'X-ST2-Session':'recording'},signal:AbortSignal.timeout(2500)});
    if(!reply.ok)throw Error();
    view.paused=!view.paused;
    view.controlEpoch++;
  }catch{
    const warning=tr('Could not change AI recording. Check the session.');
    if(!$('scope').hidden)txt('scopeStatus',warning);
    else toast(warning,true);
  }finally{
    view.saving=false;
    schedule();
  }
}
$('sharedSave').onclick=$('scopeSave').onclick=changeRecording;
function drawSharedView(s) {
  const view=s.shared;
  drawRecording(view);
  show('sharedBar',!!view);
  if(!view)return;
  const waiting=!s.last || state.stale || view.lost;
  $('sharedBar').className=view.done?'done':waiting?'waiting':'';
  txt('sharedState',view.done?tr('AI recording complete'):view.lost?
      tr(state.type==='shared'?'AI server unavailable. Reconnecting…':'Connection lost'):
      waiting?sharedLink(view.link==='live'?'waiting':view.link,view.timeouts):
      sharedLink('live')+' · '+tr(view.paused?'AI recording paused':'AI recording'));
  scope.syncShared(view);
  txt('sharedLabel',view.label||tr('Shared session'));
  txt('sharedCount',(state.focus!=null&&!view.done?tr('Display paused')+' · ':'')+
      (s.last?'#'+s.last.seq+' · ':'')+s.rows.length+tr(' packets'));
  $('sharedCount').title=tr('Latest packet');
  $('sharedBar').title=tr('Only the AI archives pause. Live display and manual recording continue.');
}
function startSharedView() {
  const s=new Session('VlasovLab ST2','ai');
  const view=s.shared={label:'',lost:false,done:false,controlEpoch:0};
  const active=()=>state.session===s && state.type==='shared';
  const accept=aiReader(s,(row,cut)=>{
    state.breakNext ||= cut;
    state.stale=false;
    state.lastPacket=Date.now();
    append(row);
  });
  let offset=0,preview=0,failures=0;
  const key=document.body.dataset.follow;
  // Only an already-open tab can ask the immediately following worker on
  // this origin for its own path. Never carry offsets, frames or POSTs over.
  async function successor(){
    if(!key || state.session!==s)return false;
    try{
      const reply=await fetch('/follow',{cache:'no-store',mode:'same-origin',redirect:'error',
        headers:{'X-ST2-Follow':key},signal:AbortSignal.timeout(1200)});
      if(!reply.ok)return false;
      const path=await reply.text();
      if(!/^\/[A-Za-z0-9_-]{32}\/$/.test(path) || path===location.pathname || state.session!==s)return false;
      if(active())finish('',false);
      await recordChain;
      if(state.session!==s)return false;
      if(view.review || state.unsaved || state.rec || state.tab!=='monitor' || document.querySelector('dialog[open]')){
        view.next=path;
        schedule();
      }else location.replace(path);
      return true;
    }catch{return false;}
  }
  async function follow(){
    if(state.session!==s || Date.now()>view.until || await successor())return;
    setTimeout(follow,1200);
  }
  function finish(error,watch=true) {
    view.review=state.focus!=null || scope.reviewing();
    view.done=!error;
    view.lost=!!error;
    state.type='file';
    state.focus??=s.last?.i??null;
    state.stale=false;
    state.warning=null;
    if(error)state.warning=()=>tr('AI stream interrupted. Last readings are frozen.')+' '+error;
    if(state.rec)stopRecording();
    scope.endShared(error);
    refresh();
    if(watch && key){
      view.until=Date.now()+300000;
      setTimeout(follow,600);
    }
  }
  async function poll() {
    if(!active())return;
    let data,headers;
    const epoch=view.controlEpoch;
    try {
      const response=await fetch('events?offset='+offset+'&preview='+preview,{cache:'no-store',signal:AbortSignal.timeout(3000)});
      if(!response.ok)throw Error(String(response.status));
      headers=response.headers;
      data=await response.arrayBuffer();
    } catch {
      if(!active())return;
      state.stale=view.lost=state.breakNext=true;
      state.warning=sharedLost;
      if(++failures===1)view.until=Date.now()+300000;
      schedule();
      if(await successor() || !active())return;
      if(Date.now()>view.until)return finish(tr('Open the current session with ST2-AI.cmd.'),false);
      setTimeout(poll,1200);
      return;
    }
    if(!active())return;
    failures=0;
    view.lost=false;
    if(state.warning===sharedLost)state.warning=null;
    view.link=headers.get('X-AI-Link');
    view.timeouts=Number(headers.get('X-AI-Timeouts'));
    if(headers.has('X-AI-Paused') && !view.saving && epoch===view.controlEpoch)
      view.paused=headers.get('X-AI-Paused')==='1';
    try {
      for(const line of new TextDecoder().decode(data).split('\n')) {
        if(!line)continue;
        const e=accept(line);
        if(e.type==='start'||e.type==='mark') {
          view.label=e.label||'';
          if(e.type==='start')s.title=e.label||new Date(s.start).toLocaleTimeString(locale());
        } else if(e.type==='gap')state.stale=true;
        else if(e.type==='stop') {
          finish(['stop','deadline','monitor packet limit','interrupt'].includes(e.reason)?'':e.reason);
          return;
        }
      }
    } catch(error) {finish(error.message);return;}
    offset=headers.has('X-AI-Offset')?Number(headers.get('X-AI-Offset')):offset+data.byteLength;
    preview=Number(headers.get('X-AI-Preview')||0);
    if(Date.now()-state.lastPacket>1500 || (view.link && view.link!=='live'))state.stale=true;
    schedule();
    setTimeout(poll,data.byteLength>500000?0:150);
  }
  startSession(s,'shared');
  poll();
}
function stopPlay() {state.play=false;clearInterval(state.playTimer);}
function focusAt(index) {
  stopPlay();
  state.focus=Math.max(0,Math.min(state.session.rows.length-1,index));
  plot.opts.zoom=null;plot.opts.cursors=[];
  refresh();
}
function resume() {
  stopPlay();
  state.focus=liveMode()?null:state.session.last.i;
  plot.opts.zoom=null;plot.opts.cursors=[];
  state.page=0;refresh();
}
function togglePlay() {
  const s=state.session;
  if(!s.last) return;
  if(state.play) {stopPlay();refresh();return;}
  if(state.focus===null) {focusAt(s.last.i);return;}
  if(liveMode()) {resume();return;}
  if(state.focus===s.last.i) state.focus=0;
  plot.opts.zoom=null;plot.opts.cursors=[];
  state.play=true;
  let time=s.rows[state.focus].t,then=performance.now();
  state.playTimer=setInterval(()=>{
    const now=performance.now();
    time+=(now-then)*parseFloat($('speed').value);then=now;
    while(state.focus<s.last.i && s.rows[state.focus+1].t<=time) state.focus++;
    if(state.focus===s.last.i) stopPlay();
    refresh();
  },50);
}
function editMark(index) {
  const s=state.session,row=s.rows[index];
  if(!row)return;
  dialog(tr('Marker · ')+clock(row.t,3),'<p>'+esc(labelOf(row))+' · '+esc(quantity(row.value,modeUnit(row),6))+'</p>'+
    '<label>'+tr('Comment')+'<input name="note" maxlength="180" value="'+esc(row.note??'')+'" placeholder="'+tr('For example, second contact')+'"></label>'+
    (row.note?'<p>'+tr('Clear the field to remove the marker.')+'</p>':''),data=>{
      let note=String(data.get('note')).trim();
      if(!row.note && !note) note=tr('Marker ')+(s.notes.length+1);
      s.mark(index,note);
      if(state.rec && index>=state.rec.from) {state.rec.dirty.add(index);flushRecording();}
      else state.unsaved=state.unsavedEdits=true;
      toast(note?tr('Marker saved in this session'):tr('Marker removed'));
      refresh();
    },tr('Save'));
}
function markCurrent() {
  const r=current();
  if(!r)return;
  const selected=r.page==='SWEEP'?sweepAt(state.session,r).find(x=>x.frequency_Hz===plot.opts.sweepHz):r;
  if(!selected) {toast(tr('Wait for a packet at the selected frequency.'));return;}
  editMark(selected.i);
}

function download(name,data,type='application/octet-stream') {
  const a=document.createElement('a');
  a.href=URL.createObjectURL(data instanceof Blob?data:new Blob([data],{type}));
  a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),10000);
}
function filename(s) {
  return 'ST2B_'+(s.origin==='demo'?'DEMO_':'')+s.title.replace(/[^\p{L}\d._-]+/gu,'_').slice(0,55)+'_'+localISO().slice(0,19).replaceAll(':','-');
}
function exportCSV(s,mode='all') {
  const rows=mode==='fresh'?s.rows.filter(dataOnly):mode==='notes'?s.notes.map(i=>s.rows[i]):s.rows;
  if(!rows.length) {toast(tr('No rows to export.'));return;}
  download(filename(s)+'_'+mode+'.csv',csv(rows,s.origin),'text/csv;charset=utf-8');
}
async function loadFile(file) {
  if(!file || !canChange()) return;
  try {
    ST2.valid(file.size<=64*1024*1024,tr('Files must be 64 MiB or smaller.'));
    const title=file.name.replace(/\.(csv|hid|st2ai)$/i,'').slice(0,100);
    let s,rx;
    if(/\.csv$/i.test(file.name)) s=readCSV(await file.text(),title);
    else if(/\.hid$/i.test(file.name)) ({s,rx}=readHID(await file.arrayBuffer(),title));
    else if(/\.st2ai$/i.test(file.name)) s=readAI(await file.text(),title);
    else throw Error(tr('Select a .csv, .hid or .st2ai file from the Beta monitor.'));
    if(state.rec||state.opening) return;
    detach();
    if(!s.last) {
      startSession(s,'closed',rx);go('diagnostics');return;
    }
    startSession(s,'file',rx);
    toast(tr('Packets loaded — ')+s.rows.length+(current()!==s.last?tr('. Showing the latest new sample.'):''));
  } catch(e) {warn(e);}
}
function startRecording() {
  if(!liveMode()||state.rec||!state.session.last) return;
  const s=state.session, from=s.rows.length;
  const title=s.title+' · '+new Date().toLocaleTimeString(locale());
  const meta=archive.create(s,from,title);
  state.rec={s,meta,from,dirty:new Set(),lastFlush:from,stopping:false};
  recordChain=Promise.resolve();
  if(state.device) {state.featureDelay=340;state.featureMessage=null;readFeature();}
  if(state.focus!=null) resume();
  toast(tr('Recording started. New packets are saved in Sessions.'));
  refresh();
}
function flushRecording(final=false) {
  const rec=state.rec;
  if(!rec || rec.failed || rec.stopping&&!final) return;
  const {s,meta,from}=rec,to=s.rows.length,dirty=[...rec.dirty];
  rec.dirty.clear();rec.lastFlush=to;
  recordChain=recordChain.then(async()=>{
    if(rec.failed) return;
    try {
      if(!meta.size && s.rows[from]?.time_local) meta.start=s.rows[from].time_local;
      await archive.save(s,meta,from,to,final,dirty);
    } catch (e) {
      rec.failed=true;
      state.unsaved=state.unsavedEdits=true;
      state.warning=()=>tr('Storage error. Recording stopped. Export your data to CSV. ')+e.message;
      if(state.rec===rec) state.rec=null;
      refresh();
    }
  });
  return recordChain;
}
async function stopRecording() {
  const rec=state.rec;
  if(!rec||rec.stopping) return;
  rec.stopping=true;
  refresh();
  await flushRecording(true);
  if(state.rec===rec) state.rec=null;
  if(!rec.failed) toast(rec.meta.size?tr('Session saved · ')+rec.meta.size+tr(' packets'):tr('No packets received since recording started.'));
  if(state.tab==='history') listArchive();
  refresh();
}
function manualSave() {
  const s=state.session;
  if(!s.last) {toast(tr('No data to save.'));return;}
  if(state.rec) {toast(tr('Stop recording before saving the full session.'));return;}
  dialog(tr('Save session'),'<p>'+tr('This browser will store all received packets, events and markers.')+'</p>'+
    '<label>'+tr('Name')+'<input name="title" maxlength="100" required value="'+esc(s.title)+'"></label>',data=>{
    const title=String(data.get('title')).trim()||s.title;
    const meta=archive.create(s,0,title),len=s.rows.length;
    archive.save(s,meta,0,len,true).then(()=>{
      if(state.session===s){
        state.unsavedEdits=false;
        if(state.type!=='usb'||len===s.rows.length)state.unsaved=false;
      }
      toast(tr('Session saved · ')+len+tr(' packets'));
      if(state.tab==='history') listArchive();
    }).catch(e=>warn(tr('Could not save. Export to CSV. ')+e.message));
  },tr('Save'));
}
async function listArchive() {
  const box=$('archive');
  try {
    const list=(await archive.list()).sort((a,b)=>Date.parse(b.start)-Date.parse(a.start));
    if(!list.length) {
      box.innerHTML='<div class="empty"><h3>'+tr('No saved sessions yet')+'</h3><p>'+tr('Start recording in Monitor or open a CSV, HID or .st2ai file.')+'</p><button id="back">'+tr('Back to monitor')+'</button></div>';
      $('back').onclick=()=>go('monitor');return;
    }
    box.innerHTML=list.map((m,i)=>{
      const active=state.rec?.meta.id===m.id;
      const tags=[m.origin==='demo'?tr('Demo'):m.origin.toUpperCase(),new Date(m.start).toLocaleString(locale()),clock(m.duration,1),
        m.modes.join(' / '),m.size+tr(' pkts'),m.notes?tr('Markers ')+m.notes:'',active?tr('Recording'):!m.complete?tr('Incomplete recording'):''];
      return '<div class="archiveItem" data-id="'+i+'"><div><strong>'+esc(m.title)+'</strong><small>'+esc(tags.filter(Boolean).join(' · '))+'</small></div>'+
        (active?'':'<div class="actions"><button data-cmd="open">'+tr('Open')+'</button><button data-cmd="csv">'+icon('download')+'CSV</button>'+
        '<button class="icon subtle" data-cmd="rename" aria-label="'+tr('Rename')+'" title="'+tr('Rename')+'">'+icon('edit')+'</button>'+
        '<button class="icon subtle" data-cmd="remove" aria-label="'+tr('Delete')+'" title="'+tr('Delete')+'">'+icon('trash')+'</button></div>')+'</div>';
    }).join('');
    box.onclick=async e=>{
      const cmd=e.target.closest('[data-cmd]')?.dataset.cmd;
      if(!cmd) return;
      const m=list[e.target.closest('[data-id]').dataset.id];
      try {
        if(cmd==='remove') dialog(tr('Delete session?'),'<p>'+esc(m.title)+' · '+m.size+tr(' packets. You cannot recover this recording in the browser.')+'</p>',
          ()=>archive.remove(m.id).then(listArchive).catch(warn),tr('Delete'),true);
        if(cmd==='rename') dialog(tr('Rename session'),'<label>'+tr('Name')+'<input name="title" maxlength="100" required value="'+esc(m.title)+'"></label>',
          data=>archive.rename(m,String(data.get('title')).trim()||m.title).then(listArchive).catch(warn),tr('Save'));
        if(cmd==='csv') exportCSV(await archive.read(m));
        if(cmd==='open' && canChange()) {
          const s=await archive.read(m);
          if(state.rec || state.opening) return;
          detach();startSession(s,'file');
        }
      } catch(err) {warn(err);}
    };
  } catch(e) {box.innerHTML='<p class="empty">'+tr('Local history is unavailable. Export measurements to CSV. ')+esc(e.message)+'</p>';}
}

/* Only Scope sends a one-shot request. Repeated reads of Feature 0 signal recording to the
   device, so the monitor performs them only during an explicit recording. */
function detach() {
  const d=state.device;
  if(!d)return;
  state.device=null;state.pending=false;state.featureMessage=null;
  scope.detached();
  d.removeEventListener('inputreport',onReport);
  if(d.opened) d.close().catch(()=>{});
}
function disconnect(lost=false) {
  if(!state.device) return;
  if(state.rec) stopRecording();
  detach();
  state.type='closed';state.focus=state.session.last?.i??null;
  state.warning=()=>lost?tr('USB disconnected. Your readings are still on screen. Reconnect the meter to continue.'):'';
  state.stale=state.inCal=false;refresh();
}
// Opening a previously granted device still requires a deliberate click.
// 1209:0001 is shared and not unique. Use it only for private testing.
const hidFilter={vendorId:0x1209,productId:0x0001,usagePage:0xff63,usage:2};
let knownDevice=null, lookupId=0;
async function findGrantedDevice() {
  const request=++lookupId;
  let meters=[];
  try {
    const devices=await hidApi?.getDevices?.() || [];
    meters=devices.filter(d=>d.vendorId===hidFilter.vendorId && d.productId===hidFilter.productId && ST2.isMeter(d));
  } catch { /* A blocked permission query must not disable the chooser. */ }
  if(request!==lookupId) return;
  knownDevice=meters.length===1?meters[0]:null;
  if(state.session) schedule();
}
async function connect(choose=false) {
  if(state.device) {disconnect();return;}
  if(!hidApi?.requestDevice || !window.isSecureContext) {
    dialog(tr('USB unavailable'),!window.isSecureContext?
      '<p>'+tr('USB access is restricted at this address. Open the file directly in Chrome or Edge, or use HTTPS or localhost.')+'</p>':
      '<p>'+tr('This browser does not support WebHID. On Windows, run ST2-Monitor.cmd or open the HTML file in Google Chrome or Microsoft Edge. Firefox does not support WebHID.')+'</p><p>'+tr('You can still use the demo and view CSV, HID and AI Mode (.st2ai) recordings.')+'</p>');
    return;
  }
  const rejoin=state.type==='closed' && state.session.origin==='usb' && state.session.rows.length<limit;
  if(!rejoin && !canChange()) return;
  state.opening=true;refresh();
  let selected;
  try {
    const devices=knownDevice && !choose?[knownDevice]:await hidApi.requestDevice({filters:[hidFilter]});
    if(!devices.length) return;
    if(devices.length!==1 || !ST2.isMeter(devices[0])) throw Error(tr('Select one VlasovLab ST2 with compatible firmware.'));
    selected=devices[0];
    if(!selected.opened) await selected.open();
    if(!rejoin) startSession(new Session('VlasovLab ST2','usb'),'usb');
    else {
      stopPlay();
      Object.assign(state,{focus:null,type:'usb',breakNext:true,stale:false,warning:null,lastPacket:Date.now(),diag:null,rx:new ST2.Calibration()});
      plot.reset();go('monitor');
    }
    state.device=selected;
    findGrantedDevice();
    selected.addEventListener('inputreport',onReport);
    toast(tr('USB connected. Select a mode on the meter.'));
  } catch(e) {
    if(selected===knownDevice) knownDevice=null;
    if(selected?.opened && selected!==state.device) selected.close().catch(()=>{});
    if(e.name!=='NotFoundError') warn(tr('Could not open VlasovLab ST2. ')+e.message);
  } finally {state.opening=false;refresh();}
}
function onReport(event) {
  if(event.target!==state.device || event.reportId!==0)return;
  try {
    const v=ST2.view(event.data,[64]);
    if(ST2.isScope(v)) {scope.receive(v);return;}
    if(ST2.isCal(v)) {
      scope.detached();
      if(!state.inCal) {
        if(state.rec) stopRecording();
        state.inCal=true;state.rx=new ST2.Calibration();
      }
      state.lastPacket=Date.now();state.stale=false;
      if(state.rx.push(v)) toast(tr('Both tables received. Open Diagnostics.'));
      schedule();return;
    }
    const row=ST2.decode(v),last=state.session.last;
    if(state.inCal || state.stale) state.breakNext=true;
    state.lastPacket=Date.now();state.inCal=state.stale=false;
    // A re-enumerated endpoint may replay its last published snapshot.
    if(last && row.seq===last.seq && row.ms===last.ms && row.page===last.page && row.status===last.status && row.hold===last.hold) return;
    row.time_local=localISO();
    if(state.diag?.diag_ms!=null && Date.now()-state.lastFeature<2400) Object.assign(row,state.diag);
    append(row);
  } catch(e) {
    state.errors++;
    if(state.errors===1) warn(tr('Corrupt or incompatible packet. ')+e.message);
  }
}
async function readFeature() {
  const device=state.device;
  if(!device || state.pending) return;
  state.pending=true;state.lastFeature=Date.now();
  try {
    const v=await device.receiveFeatureReport(0);
    if(device!==state.device) return;
    state.diag=ST2.diagnostics(v);
    const short=state.diag.diag_ms==null;
    state.featureDelay=short?1000:340;
    state.featureMessage=short?()=>tr('Short ST2BLOG reply. Recording is acknowledged, but signal path diagnostics are unavailable.'):null;
  } catch(e) {
    if(device!==state.device) return;
    state.diag=null;state.featureDelay=4000;
    state.featureMessage=()=>tr('No ST2BLOG reply. The meter may sleep or power off on its timer. Readings arrive separately.');
  } finally {
    if(device===state.device) {state.pending=false;schedule();}
  }
}
if(hidApi) {
  hidApi.addEventListener('disconnect',e=>{
    if(e.device===knownDevice) knownDevice=null;
    if(e.device===state.device) disconnect(true);
    findGrantedDevice();
  });
  hidApi.addEventListener('connect',findGrantedDevice);
  findGrantedDevice();
}
function tick() {
  if(state.type==='demo') {
    // Limit catch-up in a background tab. Preserve time gaps on resumption.
    const expected=Math.floor((Date.now()-demoEpoch)/100);
    if(expected-demoIndex>20) {demoIndex=expected;state.breakNext=true;}
    while(demoIndex<=expected && state.type==='demo') append(example(state.example,demoIndex++));
    return;
  }
  if(!state.device) return;
  if(!$('scope').hidden)scope.refreshControl();
  const now=Date.now(),age=now-state.lastFeature;
  if(!state.stale && now-state.lastPacket>4000) {state.stale=true;state.inCal=false;schedule();}
  // SWEEP only publishes completed rows. HOLD can silence the input endpoint
  // while control transfers and the recorder should remain active.
  if(state.rec && !state.rec.stopping && age>=state.featureDelay) readFeature();
  if(state.tab==='diagnostics' && age>=3200 && $('feature').disabled && !state.rec && !state.pending) schedule();
}
function exportCal(action) {
  const pair=state.rx.done;
  if(!pair) return;
  if(action!=='csv') {download(action==='0'?'factory.cal':'working.cal',pair.tables[Number(action)]);return;}
  const views=pair.tables.map(a=>new DataView(a.buffer,a.byteOffset,a.byteLength));
  const rows=[tr('Offset;V;Hz;Field;Unit;Backup;Working;Working minus backup;Bit mismatch')];
  const points=['SHORT',tr('1 Ω'),tr('10 Ω'),tr('100 Ω'),tr('1 kΩ'),tr('10 kΩ'),tr('100 kΩ'),tr('1 MΩ'),tr('10 MΩ'),'OPEN'];
  for(let i=0;i<242;i++) {
    const id=i<200?Math.floor(i/10):i%20;
    const field=i<200?points[i%10]:i<220?tr('C at OPEN'):i<240?tr('L at SHORT'):i===240?tr('10 V voltmeter'):tr('Marker mask');
    const unit=i<200?tr('Ω'):i<220?tr('µF'):i<240?tr('mH'):i===240?tr('V/V'):tr('bits');
    const [a,b]=views.map(v=>i===241?v.getUint32(i*4,true):v.getFloat32(i*4,true));
    rows.push(['0x'+(i*4).toString(16),i<240?ST2.levels[Math.floor(id/5)]:'',i<240?ST2.frequencies[id%5]:'',
      field,unit,a,b,i===241?'XOR '+((a^b)>>>0):b-a,+(views[0].getUint32(i*4,true)!==views[1].getUint32(i*4,true))].join(';'));
  }
  download('ST2B_compare.csv','\uFEFF'+rows.join('\r\n'),'text/csv;charset=utf-8');
}

function editPlot() {
  const opts=plot.opts,axis=plot.geometry.axes[0];
  const check=(name,label,checked)=>'<label><input type="checkbox" name="'+name+'" '+(checked?'checked':'')+'>'+label+'</label>';
  const field=(key,label,value)=>'<label>'+label+'<input name="'+key+'" inputmode="decimal" value="'+number(value/axis.scale,8).replace('−','-')+'"></label>';
  dialog(tr('Graph settings'),
    check('grid',tr('Show grid'),opts.grid)+check('mean',tr('Show mean lines'),opts.mean)+
    check('marks',tr('Show markers and events'),opts.marks)+'<hr>'+
    check('fixed',tr('Fix range for ')+esc(axis.ch.name)+(axis.unit?tr(' in ')+esc(axis.unit):''),opts.fixed)+
    '<div class="actionLine">'+field('low',tr('Minimum'),axis.low)+field('high',tr('Maximum'),axis.high)+'</div><p id="badRange" class="warn"></p>'+
    '<p>'+tr('Axes scale independently. Raw and smoothed voltage share an automatic scale. Drag on the graph to zoom.')+'</p>',
    data=>{
      const range=['low','high'].map(k=>Number(String(data.get(k)).replace(',','.'))*axis.scale);
      if(data.has('fixed') && (!range.every(finite)||range[0]>=range[1] || !finite(range[1]-range[0]))) {
        txt('badRange',tr('Enter two limits. Maximum must be greater than minimum.'));return false;
      }
      Object.assign(opts,{mean:data.has('mean'),marks:data.has('marks'),grid:data.has('grid'),fixed:data.has('fixed')?range:null});
      refresh();
    },tr('Apply'));
}
function reference() {
  if(!current())return;
  const a=plot.geometry.axes[0],initial=plot.opts.reference, key=plot.opts.configKey;
  const val=initial?.base??a.s.mean;
  const value=finite(val)?number(val/a.scale,7).replace('−','-'):'';
  const unit=a.unit?tr(' in ')+esc(a.unit):'';
  dialog(tr('Reference comparison'),
    '<label>'+tr('Reference for ')+esc(a.ch.name)+unit+'<input name="base" inputmode="decimal" maxlength="24" value="'+value+'"></label>'+
    '<label>'+tr('Tolerance, ± %')+'<input name="tolerance" inputmode="decimal" maxlength="12" value="'+(initial?.tolerance??'')+'" placeholder="'+tr('Optional')+'"></label>'+
    '<p class="warn" id="refError"></p><p>'+tr('A dashed line shows the reference when it falls within the axis range.')+'</p>'+
    (initial?'<button type="button" id="clearComparison">'+icon('close')+tr('Remove reference')+'</button>':''),
    data=>{
      if(plot.opts.configKey!==key) {toast(tr('Mode changed. Set the reference again.'),true);return;}
      const raw=String(data.get('base')).trim(),tol=String(data.get('tolerance')).trim();
      const base=Number(raw.replace(',','.'))*a.scale,tolerance=tol?Number(tol.replace(',','.')):null;
      if(raw && (!finite(base) || tol && (!finite(tolerance) || tolerance<0 || !base))) {
        txt('refError',tr('Check the reference and tolerance. Leave tolerance blank for a zero reference.'));return false;
      }
      plot.opts.reference=raw?{base,tolerance}:null;
      refresh();
    },tr('Apply'));
  if(initial)$('clearComparison').onclick=()=>{
    $('dialog').close();
    $('removeReference').click();
  };
}
function pickChannel(el,index) {
  const r=current();if(!r) return;
  const options=plot.opts,active=plot.choose(r);
  const items=channels(r).filter(ch=>!index || ch.key!==active[0].key).map(ch=>[
    ch.name+' · '+ch.label,'wave',()=>{
      if(index===0) {
        if(active[1]?.key===ch.key) options.b=active[0].key;
        options.a=ch.key;options.fixed=null;options.reference=null;
      } else options.b=ch.key;
      refresh();
    },ch.key===active[index]?.key
  ]);
  if(index) items.push([tr('Hide channel'),'close',()=>{options.b='off';refresh();},!active[1]]);
  menu(el,items);
}
function cursors() {
  if(!current())return;
  if(!plot.opts.cursors.length && state.focus==null) focusAt(state.session.last.i);
  if(!plot.toggleCursors())toast(tr('Two new samples are needed for comparison.'));
  refresh();
  if(plot.opts.cursors.length && !$('cursorTip').offsetWidth)toast(tr('Drag A or B · Δ = B − A'));
}
function expand() {
  if(!current())return;
  const on=$('chart').classList.toggle('full');
  $('expand').innerHTML=icon(on?'collapse':'expand');
  const label=on?tr('Restore graph'):tr('Expand graph');
  $('expand').title=label+' (F)';$('expand').setAttribute('aria-label',label);
  for(const el of [document.querySelector('header'),$('journal'),$('meter'),$('timeline')]) el.inert=on;
  schedule();
}

$$('[data-nav]').forEach(button=>button.onclick=()=>go(button.dataset.nav));
$$('[data-table]').forEach(button=>button.onclick=()=>{if($('journalBody').hidden) setJournal(true);resetTable(button.dataset.table);refresh();});
$$('[data-window]').forEach(button=>button.onclick=()=>{
  Object.assign(plot.opts,{seconds:+button.dataset.window,zoom:null,cursors:[]});refresh();
});
$$('[data-action=import]').forEach(b=>b.onclick=()=>$('file').click());
$$('[data-action=save], #save').forEach(b=>b.onclick=manualSave);
$$('[data-cal]').forEach(b=>b.onclick=()=>exportCal(b.dataset.cal));
$('file').onchange=e=>{const f=e.target.files[0];e.target.value='';loadFile(f);};
$('connect').onclick=()=>{
  if(scopeDemo)return $('source').click();
  if(state.type!=='shared')return connect();
  resetTable('notes');setJournal(true);go('monitor');
  $('journal').scrollIntoView({block:'nearest'});
};
$('feature').onclick=readFeature;
$('source').onclick=()=>menu($('source'),[
  ...(document.body.dataset.shared && !state.session.shared?[[tr('Resume shared view'),'wave',()=>{
    if(!canChange())return;
    detach();startSharedView();
  }]]:[]),
  [tr('Open file…'),'upload',()=>$('file').click()],[tr('My sessions'),'folder',()=>go('history')],
  ...($('help').offsetWidth?[]:[[tr('Help'),'help',()=>$('help').click()]]),
  ...(knownDevice && !state.device && state.type!=='shared'?[[tr('Choose another device…'),'usb',()=>connect(true)]]:[]),
  ...(state.type==='usb'?[[tr('New USB session'),'usb',()=>{
    if(!canChange())return;
    startSession(new Session('VlasovLab ST2','usb'),'usb');
  }]]:[]),'',tr('Simulated data'),
  ...Object.entries(examples).map(([k,title])=>[tr(title),'wave',()=>{
    if(!canChange())return;
    detach();startDemo(k);
  },state.type==='demo' && k===state.example])
]);
$('export').onclick=()=>menu($('export'),[
  [tr('All packets · CSV'),'table',()=>exportCSV(state.session)],
  [tr('New samples · CSV'),'list',()=>exportCSV(state.session,'fresh')],
  [tr('Markers · CSV'),'mark',()=>exportCSV(state.session,'notes')],
  [tr('Graph · PNG'),'photo',async()=>{
    const s=state.session, name=filename(s);
    const png=await plot.picture((s.origin==='demo'?tr('Demo · '):'')+s.title);
    if(png) download(name+'.png',png);
  }]
]);
$('record').onclick=()=>state.rec?stopRecording():startRecording();
$('pause').onclick=togglePlay;$('mark').onclick=$('markHere').onclick=markCurrent;
$('beginning').onclick=()=>focusAt(0);
$('previous').onclick=()=>focusAt(state.focus-1);
$('next').onclick=()=>focusAt(state.focus+1);
$('scrub').oninput=e=>focusAt(+e.target.value);
$('latest').onclick=resume;
$('plotState').onclick=e=>{if(e.target.id==='unzoom'){plot.opts.zoom=null;refresh();}};
$('channelA').onclick=e=>pickChannel(e.currentTarget,0);
$('channelB').onclick=e=>pickChannel(e.currentTarget,1);
$('sweepHz').onchange=e=>{
  Object.assign(plot.opts,{sweepHz:+e.target.value,cursors:[],zoom:null,fixed:null});
  refresh();
};
$('plotSettings').onclick=()=>{if(current())editPlot();};$('reference').onclick=reference;
$('removeReference').onclick=()=>{
  plot.opts.reference=null;refresh();$('reference').focus({preventScroll:true});
};
$('hideCursors').onclick=()=>{cursors();$('cursors').focus({preventScroll:true});};
$('expand').onclick=expand;$('cursors').onclick=cursors;
$('filter').onchange=()=>{resetTable();refresh();};
$('firstPage').onclick=()=>{state.page=0;refresh();};
$('newer').onclick=()=>{state.page--;refresh();};
$('older').onclick=()=>{state.page++;refresh();};
$('readings').onclick=e=>{
  const mark=e.target.closest('button[data-mark]'),row=e.target.closest('tr[data-index]');
  if(mark) editMark(+mark.dataset.mark);
  else if(row) {
    const r=state.session.rows[+row.dataset.index];
    if(r?.page==='SWEEP') {
      plot.opts.sweepHz=r.frequency_Hz;
      $('sweepHz').value=r.frequency_Hz;
    }
    focusAt(+row.dataset.index);$('timeline').scrollIntoView({block:'nearest'});
  }
};
$('readings').onkeydown=e=>{if(e.target.matches('tr') && e.key==='Enter') e.target.click();};
$('help').onclick=()=>guide.open();
$('scopeHelp').onclick=()=>guide.open('scope');
window.addEventListener('keydown',e=>{
  if(e.ctrlKey || e.metaKey || e.altKey || $('dialog').open)return;
  if(e.key==='F1' || (e.key==='?' && !e.target.matches('input,textarea'))){
    e.preventDefault();
    if(!$('guide').open && !e.repeat)guide.open();
    return;
  }
  if(!$('scope').hidden && !$('guide').open && e.key==='Escape'){
    e.preventDefault();scope.close();return;
  }
  if($('guide').open || !$('scope').hidden || menuVisible() || state.tab!=='monitor' ||
     e.target.matches('input,select,textarea') || e.repeat&&!e.key.startsWith('Arrow')) return;
  if(e.code==='Escape') {
    if($('chart').classList.contains('full')) expand();
    else if(plot.opts.cursors.length) cursors();
    else if(plot.opts.zoom) {plot.opts.zoom=null;refresh();}
    else if(liveMode()) resume();
    return;
  }
  if(e.code==='KeyS'){scope.open();return;}
  if(!current())return;
  const actions={KeyM:markCurrent,KeyR:()=>$('record').click(),KeyF:expand,KeyC:cursors,
    ArrowLeft:()=>focusAt(current().i-1),ArrowRight:()=>focusAt(current().i+1),Space:togglePlay};
  if(e.code==='Space' && e.target.matches('button') && e.target.matches(':focus-visible'))return;
  if(actions[e.code]) {e.preventDefault();actions[e.code]();}
});
window.addEventListener('dragover',e=>{if(e.dataTransfer.types.includes('Files')){e.preventDefault();show('drop');}});
window.addEventListener('dragleave',e=>{if(!e.relatedTarget)show('drop',false);});
window.addEventListener('drop',e=>{
  e.preventDefault();show('drop',false);
  if($('guide').open)return;
  if(!$('scope').hidden)scope.importFile(e.dataTransfer.files[0]);
  else if(!$('dialog').open)loadFile(e.dataTransfer.files[0]);
});
window.addEventListener('beforeunload',e=>{
  if(state.rec || state.unsaved && (state.type!=='usb' || state.unsavedEdits)) {e.preventDefault();e.returnValue='';}
});
window.addEventListener('pagehide',()=>{
  if(state.rec) flushRecording();
  detach();
});
document.addEventListener('visibilitychange',()=>{
  if(document.hidden && state.rec) flushRecording();
  if(!document.hidden) schedule();
});
window.addEventListener('resize',()=>{closeMenu();schedule();});
new ResizeObserver(schedule).observe($('plotBody'));
// Use spare vertical room for full parameter names, without shrinking the plot.
new ResizeObserver(([entry])=>{
  const panel=entry.target;
  const h=entry.contentRect.height;
  requestAnimationFrame(()=>{
    panel.classList.toggle('details',h>=360);
    panel.classList.toggle('stack',h>=500);
  });
}).observe(document.querySelector('.meterTop'));
// The journal can be collapsed independently of the banner. Keep counts live.
const shortScreen=matchMedia('(min-width: 761px) and (max-height: 800px)');
let journalPreference=null;
try { journalPreference=localStorage.getItem('st2.journal'); } catch {}
function setJournal(open) {
  if(open!=null) {
    journalPreference=open?'open':'closed';
    try { localStorage.setItem('st2.journal',journalPreference); } catch {}
  }
  open=journalPreference==null?!shortScreen.matches:journalPreference==='open';
  const button=$('toggleJournal');
  button.setAttribute('aria-expanded',String(open));
  button.title=open?tr('Collapse log'):tr('Expand log');
  button.setAttribute('aria-label',button.title);
  $('journal').classList.toggle('folded',!open);
  show('journalBody',open);
}
$('toggleJournal').onclick=()=>{setJournal($('journalBody').hidden);refresh();};
shortScreen.addEventListener('change',()=>{setJournal();schedule();});
function applyLanguage() {
  document.documentElement.lang=lang;
  translateUI();
  if(!$('scope').hidden)scope.relabel();
  for(const button of $$('.language')){
    button.textContent=lang.toUpperCase();
    button.title=lang==='en'?'Language · Переключить на русский':'Язык · Switch to English';
    button.setAttribute('aria-label',button.title);
  }
  show('toast',false);
  show('tooltip',false);
  setJournal();
  if(!state.session) return;
  if(state.type==='demo') state.session.title=tr(examples[state.example]);
  go(state.tab);
}
$('language').onclick=$('scopeLanguage').onclick=()=>{
  lang=lang==='en'?'ru':'en';
  let saved=false;
  try {localStorage.setItem('st2.lang',lang);saved=true;} catch {}
  applyLanguage();
  if(!saved)toast(tr('The language changed for this window. Browser storage is blocked.'),true);
};
applyLanguage();
if(document.body.dataset.shared)startSharedView();
else startDemo('L');
setInterval(tick,100);
if(scopeDemo)scope.open();
