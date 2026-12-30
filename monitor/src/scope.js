const scope=(()=>{
  const panel=$('scope'),canvas=$('scopePlot'),frames=$('scopeFrames'),time=$('scopeTime'),axis=$('scopeAxis');
  const {keys}=ScopeData;
  const colors={U:'#58ebff',I:'#ff6eab',J1:'#ffda67',DAC:'#8ee8ac'};
  const names={U:'Voltage',I:'Current',J1:'J1',DAC:'Drive table'};
  const history=[],hidden=new Set();
  const sharedScope=()=>document.body.dataset.aiScope && state.type==='shared';
  let aiLast=0, aiPoll=0,connection=0;
  let selected,frame,stats={},zero,rx,deadline,timer,repeating=false,zoom,mouse,drag,plot,importId=0;
  let ticket=Date.now()>>>0;
  const fmt=(n,d=2)=>n.toFixed(d).replace('.',decimal()).replace(/^-/,'−');
  const signed=(n,d=2)=>(n>0?'+':'')+fmt(n,d);
  const scale=$('j1Scale'),divisions=[5,10,20,50,100,200,250,500,1000,2000,5000,10000,20000];
  const block=$('scopeBlock'),j1Block=$('j1Block');
  const tripButton=$('scopeWindows').querySelector('button'),tripKey='st2.scope.window.J1';
  let tripVisible=true,tripRange;
  try{tripVisible=localStorage.getItem(tripKey)!=='off';}catch{}
  tripButton.onclick=()=>{
    if(!tripRange)return;
    tripVisible=!tripVisible;
    try{localStorage.setItem(tripKey,tripVisible?'on':'off');}catch{}
    windowControls();draw();
  };
  let cycle,j1Ref,scaleLang;
  let pointsOnly=false;
  const eligible=k=>!pointsOnly || k!=='DAC';
  const visible=k=>eligible(k) && !hidden.has(k);
  const alone=()=>cycle && visible('J1') && !available().some(k=>k!=='J1' && visible(k));
  function styleLabel(){
    const b=$('scopeStyle');
    b.setAttribute('aria-pressed',String(pointsOnly));
    b.querySelector('span').textContent=tr(pointsOnly?'Points':'Lines');
    b.title=tr(pointsOnly?'Switch to lines and restore the DAC table':'Show only ADC points and hide the DAC table');
    b.setAttribute('aria-label',b.title);
  }
  function traceStyle(points){
    pointsOnly=points;
    if(!available().some(visible))hidden.delete(available()[0]);
    update();
  }
  // Scope Y is local to the plot. The PC grid has four divisions on each
  // side of zero. Device gain and the four-division meter display are separate.
  const halfGrid=4,scopeY=$('scopeYScale'),overflowY=$('scopeYOverflow');
  const stepsMV=[5,10,20,50,100,200,500,1000,2000,5000,10000,20000];
  const priceY=mv=>number(mv>=1000?mv/1000:mv,6)+' '+tr(mv>=1000?'V/div':'mV/div');
  let yLanguage;
  function showScopeY(units){
    const show=frame.wave===5 && !!units;
    scopeY.hidden=!show;
    overflowY.hidden=!show || !units.overflow;
    if(!show)return;
    if(yLanguage!==lang){
      const choice=scopeY.value||'auto';
      scopeY.replaceChildren(new Option('','auto'),...stepsMV.map(mv=>new Option('Y · '+priceY(mv),mv)));
      scopeY.value=choice;
      yLanguage=lang;
    }
    const label='Y '+tr('Auto')+' · '+priceY(units.autoStep*1000);
    if(scopeY.options[0].text!==label)scopeY.options[0].text=label;
    if(!overflowY.hidden){
      const message=units.overflow+' '+tr('Y outside scale')+' · ±'+quantity(units.step*halfGrid,'V',5);
      if(overflowY.textContent!==message)overflowY.textContent=message;
    }
  }
  // Auto uses the whole frame even when horizontally zoomed.
  function channelUnits(k){
    if(axis.value!=='physical')return null;
    const factor=ScopeData.unitsPerCode(frame,k);
    if(!factor)return null;
    const {min,max}=stats[k],base=baseline(k),unit=k==='I'?'A':'V';
    const peak=Math.max(1,Math.abs(min-base),Math.abs(max-base))*factor;
    const target=peak*1.04/halfGrid,order=10**Math.floor(Math.log10(target));
    const autoStep=[1,2,2.5,5,10].find(d=>d*order>=target)*order;
    const manual=frame.wave===5 && stepsMV.includes(Number(scopeY.value));
    const step=manual?Number(scopeY.value)/1000:autoStep;
    const tick=frame.wave===5 && step<1?{scale:.001,unit:tr('mV')}:scaleFor(step,unit);
    const value=code=>(code-base)*factor;
    const bound=halfGrid*step;
    const overflow=manual?((value(max)>bound?'↑':'')+(value(min)<-bound?'↓':'')):'';
    return {value,step,autoStep,tick,overflow,reading:code=>(code>base?'+':'')+quantity(value(code),unit),
      span:quantity((max-min)*factor,unit),range:number(value(min)/tick.scale)+' … '+number(value(max)/tick.scale)+' '+tick.unit};
  }
  // U/I gain and shunt can switch between two consecutive J1 ×1 windows.
  // Never apply a live reference to a file or to a different USB connection.
  const sourceId=()=>selected.journalId??(selected.source==='usb'?'usb'+selected.connection:selected.source);
  const reference=()=>j1Ref?.source===sourceId()?j1Ref:null;
  const midpoint=()=>reference()?.code??frame.pa2??2048;
  const quietJ1=()=>frame.guardSelected;
  const rangeLabel=([begin,end])=>begin+'–'+(end-1);
  const blockLabel=f=>f.j1Index+'/'+f.blocks;
  const guardMv=mean=>signed(ScopeData.j1mv(mean-frame.pa2),1)+' '+tr('mV');
  function windowInfo(){
    const w=frame.guardWindows;
    return 'J1 '+blockLabel(frame)+' · PA2 · DC '+rangeLabel(w.warning)+' · '+guardMv(cycle.mean)+
      ' / '+tr('Trip window')+' '+rangeLabel(w.trip)+' · '+guardMv(cycle.tripMean)+
      ' / PRE '+rangeLabel(w.pre)+' · '+guardMv(cycle.preMean);
  }
  function windowControls(){
    $('scopeWindows').hidden=!tripRange;
    if(!tripRange)return;
    tripButton.title=windowInfo();
    tripButton.setAttribute('aria-label',tr('J1 trip window')+' '+rangeLabel(tripRange));
    tripButton.setAttribute('aria-pressed',String(tripVisible));
  }
  const mv=code=>ScopeData.j1mv(code-midpoint());
  function j1Axis(){
    const peak=Math.max(Math.abs(mv(stats.J1.min)),Math.abs(mv(stats.J1.max)));
    if(scale.value==='adc')return {step:0,overflow:false};
    const step=scale.value==='auto'?divisions.find(d=>d*4>=peak*1.05):Number(scale.value);
    return {step,overflow:peak>step*4};
  }
  function j1Tools(){
    $('j1Tools').hidden=!cycle;
    if(!cycle)return;
    const unit=tr('mV/div');
    if(scaleLang!==lang){
      const value=scale.value||'auto';
      scale.replaceChildren(new Option(tr('Auto')+' · '+unit,'auto'),
        ...divisions.map(d=>new Option(d+' '+unit,d)),new Option(tr('ADC codes'),'adc'));
      scale.value=value;scaleLang=lang;
    }
    const {step,overflow}=j1Axis(),ref=reference();
    scale.options[0].textContent=tr('Auto')+' · '+(scale.value==='auto'?step+' ':'')+unit;
    $('j1Zero').title=tr(quietJ1()?'Use the warning window mean as J1 zero':'Use the last cycle of this block as J1 zero');
    $('j1Zero').setAttribute('aria-label',$('j1Zero').title);
    $('j1Zero').disabled=cycle.clipped;
    $('j1Clear').hidden=!ref;
    const source='J1 · 0 '+tr('mV')+' ≈ '+tr('ADC')+' '+(ref?fmt(ref.code,3)+' · '+tr('Frame')+' #'+ref.id+
      (ref.block?' · '+tr(ref.block):''):frame.j1Block?fmt(frame.pa2,4)+' · PA2':'2048 · '+tr('nominal midpoint'));
    const warning=[cycle.clipped?tr('Near ADC rail'):'',overflow && visible('J1')?tr('Outside scale'):''].filter(Boolean).join(' · ');
    return {source,warning};
  }
  const dc=()=>frame.wave===4;
  const single=()=>frame.wave===4 || frame.wave===5;
  // Keep the optional direct-USB waveform sequence separate from ST2B and AI archives.
  const sequence=$('scopeSequence'),savedFrames=[];
  let collecting=false;
  function sequenceLabel(){
    const direct=selected?.source==='usb' && selected===history[0] && selected.connection===connection && frame?.wave===5 && state.device;
    sequence.hidden=!direct && !savedFrames.length;
    sequence.textContent=savedFrames.length?tr('Save frames')+' · '+savedFrames.length:tr('Record frames');
    sequence.setAttribute('aria-pressed',String(collecting));
  }
  sequence.onclick=()=>{
    if(savedFrames.length){
      collecting=false;
      download('ST2_Scope_'+localISO().slice(0,19).replaceAll(':','-')+'.scp1.jsonl',savedFrames.join(''),'application/x-ndjson');
      savedFrames.length=0;
    }else if(selected?.source==='usb' && selected.connection===connection && frame?.wave===5 && state.device){
      collecting=true;saveFrame(selected);
      if(!repeating)$('scopeLive').click();
    }
    sequenceLabel();
  };
  function saveFrame(item){
    if(!collecting)return;
    const f=item.data;
    if(f.wave!==5 || item.connection!==connection || !item.raw){collecting=false;return;}
    savedFrames.push(JSON.stringify({count:savedFrames.length+1,seq:f.seq,ms:f.ms,raw:item.raw})+'\n');
    if(savedFrames.length>=10000)collecting=false;
  }
  let previousAxis='raw',singleAxis='physical',requested=null,setupToken='',setupTimeout;
  const tools=singleScopeTools(applyProfile,draw,()=>plot);
  function confirmSetup(ok,reason){
    requested=null;setupToken='';clearTimeout(setupTimeout);
    tools.complete(ok,reason);
  }
  async function applyProfile(values,key){
    if(selected.source==='usb' && selected.connection===connection && state.device && !state.inCal){
      // Drop the previous preview ticket before issuing a single explicit write.
      clearTimeout(timer);clearTimeout(deadline);rx=null;
      requested=values;
      return capture();
    }
    if(!sharedScope() || selected.source!=='ai' || !key || !repeating)return confirmSetup(false);
    const token=aiPoll;
    requested=values;
    try{
      const response=await fetch('scope-setup',{method:'POST',headers:{'X-ST2-Session':'scope',
        'X-ST2-Key':key,'X-ST2-Profile':values.join(',')},signal:AbortSignal.timeout(2000)});
      if(response.status!==202)throw Error();
      const id=await response.text();
      if(token!==aiPoll)return;
      setupToken=id;
      setupTimeout=setTimeout(()=>confirmSetup(false),6500);
    }catch{if(token===aiPoll)confirmSetup(false);}
  }
  const available=()=>keys.filter(k=>frame[k].length);
  const sampleOffset=k=>k==='J1'?frame.j1Offset||0:0;
  const sequential=()=>!single() && time.value==='real';
  const at=(k,i)=>ScopeData.time(frame,k,i,sequential());
  const duration=()=>dc()?at('J1',frame.times.length-1):frame.wave===5?at('J1',400):at(alone() || frame.J1.length && frame.lab!==2?'J1':'I',400);
  const timeLabel=t=>number(t>=1000?t/1000:t,6)+' '+tr(t>=1000?'ms':'µs');
  const config=f=>[f.fi,f.level,f.ref,f.gu,f.gi,f.wave,f.side,f.amp,f.mode,f.J1.length,f.jgain,f.lab,f.last,f.div,f.trigger].join('/');
  function baseline(k){
    if(dc())return frame.refSum/20;
    if(frame.wave===5)return frame.pa2;
    return zero?.config===config(frame) && k!=='DAC'?zero.means[k]:2048;
  }
  let lastMessage='',lastControl;
  function status(msg,busy=false){
    lastMessage=msg;
    $('scopeStatus').textContent=typeof msg==='function'?msg():tr(msg);
    $('scopeStatus').classList.toggle('busy',busy);
  }
  function stop(){
    scopeDemo?.pause(selected);
    aiPoll++;
    collecting=false;sequenceLabel();
    tools.setKey('');
    if(requested)confirmSetup(false);
    clearTimeout(deadline);clearTimeout(timer);rx=null;repeating=false;
    $('scopeLive').setAttribute('aria-pressed','false');
    $('scopeSingle').disabled=!(state.device || sharedScope()) || state.inCal;
  }
  function fail(msg){stop();status(msg);}
  function detached(){
    connection++;
    tools.cancel();
    zero=j1Ref=null;
    if(panel.hidden)return;
    fail('USB capture stopped. Check the connection and leave CAL TX.');
    $('scopeSingle').disabled=$('scopeLive').disabled=true;
  }
  function capture(){
    if(sharedScope())return sharedFrame(++aiPoll);
    const d=state.device;
    if(panel.hidden || !d || state.inCal)return detached();
    if(rx)return;
    importId++;
    // Repeat always returns to SCP01 once the setup ticket is confirmed.
    ticket=(ticket+1)>>>0 || 1;
    const pending=rx=new ScopeData.Receiver(ticket,true);
    const bytes=requested?ScopeData.setup(ticket,...requested):new Uint8Array(48);
    if(!requested){
      bytes.set(new TextEncoder().encode('ST2SCP01'));
      new DataView(bytes.buffer).setUint32(8,ticket,true);
    }
    $('scopeSingle').disabled=true;
    status(repeating && !panel.classList.contains('waitingFrame')?'Repeating · Displaying the last complete frame':'Waiting for a complete ADC frame…',true);
    deadline=setTimeout(()=>fail('No frame received. Select a measurement, release HOLD and check that Scope firmware is installed.'),4200);
    Promise.resolve().then(()=>{
      if(rx!==pending || d!==state.device)return;
      if(requested){
        const row=state.session.last;
        if(row?.page!=='SCOPE' || row.hold || row.sleep || state.inCal || Date.now()-state.lastPacket>=1500)
          return fail('Settings not confirmed. Check Scope and RUN.');
      }
      return d.sendFeatureReport(0,bytes);
    }).catch(()=>{
      if(rx===pending)fail('The meter rejected the request. Scope requires updated firmware and direct USB access.');
    });
  }
  function showControl(c,count){
    lastControl=c?[c,count]:null;
    const el=$('scopeControl');
    el.hidden=!c||c.state==='idle';
    if(el.hidden)return;
    const q=c.actual?.count===count?c.quality:null;
    const final=['done','stopped'].includes(c.state);
    const names={starting:'Starting',setting:'Switching',waiting:'Waiting for contact',settling:'Settling',
      collecting:'Hold steady',monitoring:'Monitoring',releasing:'Returning control',done:'Release the tips',stopped:'Stopped'};
    const pct=v=>v==null?'—':fmt(v)+'%';
    const parts=[tr(names[c.state]),c.label,c.step+'/'+c.total];
    if(c.state==='stopped')parts.push(tr(c.reason));
    if(c.state==='collecting')parts.push(c.collected+'/'+c.target);
    if(q&&!final){
      parts.push('U ×'+c.actual.gu+'   I ×'+c.actual.gi,'I H2 '+pct(q.I.h2),'H3 '+pct(q.I.h3),
                 'THD₂₋₅ I '+pct(q.I.thd),'U '+pct(q.U.thd),...q.warnings.map(x=>tr(x)));
    }
    if(c.results.length){
      const bad=c.results.filter(x=>x.rejected).length;
      if(bad)parts.push(tr('Excluded')+' '+bad);
      if(final)parts.push(...c.results.map(x=>
        x.hz/1000+'k '+fmt(x.level,1)+'V '+x.method.toUpperCase()+' I×'+(x.gi||1)+' '+
        (x.rejected?(x.quality?.I?.thd!=null&&x.rejected==='I THD'?'THD '+pct(x.quality.I.thd):tr(x.rejected)):
        fmt(x.median_nH,1)+' '+tr('nH')+(x.warnings.length?' *':''))));
      if(final&&c.results.some(x=>x.warnings?.length))parts.push(tr('* Check voltage waveform'));
    }
    el.classList.toggle('warn',c.state==='stopped'||!!(!final&&q?.warnings.length));
    el.textContent=parts.join('   ·   ');
  }
  // The recorder owns HID. The live preview also runs while archiving is paused.
  function reviewing(){
    return !panel.hidden && (!repeating || selected?.source==='file');
  }
  function syncShared(view){
    if(!sharedScope() || panel.hidden || repeating || selected?.source!=='ai' || $('scopeSingle').disabled)return;
    status(()=>tr('Display paused')+' · '+(view.lost?sharedLost():
      sharedLink(view.link,view.timeouts)+' · '+tr(view.paused?'AI recording paused':'AI recording')));
  }
  function endShared(error){
    if(panel.hidden || !document.body.dataset.aiScope)return;
    stop();
    showControl(null);
    $('scopeLive').disabled=true;
    status(()=>tr(error?'Connection lost':'AI recording complete')+
      (frame?' · '+tr('Last captured frame'):'')+' · '+tr('Open the current session with ST2-AI.cmd.'));
  }
  async function sharedFrame(token){
    const active=()=>token===aiPoll && !panel.hidden;
    if(!active())return;
    if(!sharedScope())return fail('AI recording complete');
    $('scopeSingle').disabled=true;
    const messages={waiting:'Waiting for USB',idle:'Select a measurement and release HOLD.',
      mismatch:'Settings not confirmed. Check Scope and RUN.',timeout:'No frame received. Select a measurement, release HOLD and check that Scope firmware is installed.',
      request:'Waiting for a complete ADC frame…',invalid:'Invalid or incomplete scope frame.',
      rejected:'Scope request rejected. Check firmware and USB.',stopped:'AI recording complete'};
    try{
      const response=await fetch('scope',{cache:'no-store',signal:AbortSignal.timeout(1600)});
      if(!response.ok)throw Error();
      const s=await response.json();
      if(!active())return;
      const link=response.headers.get('X-AI-Link');
      const timeouts=Number(response.headers.get('X-AI-Timeouts'));
      const paused=response.headers.has('X-AI-Paused')?response.headers.get('X-AI-Paused')==='1':state.session.shared?.paused;
      tools.setKey(repeating && (!link || link==='live') && s.state==='live'?s.setup_key:'');
      if(setupToken && s.setup?.id===setupToken && s.setup.state!=='pending'){
        const ok=s.setup.state==='applied' && s.wave===5 && s.count>=s.setup.count && tools.match(ScopeData.decode(s.raw),requested);
        confirmSetup(ok);
      }
      if(s.state==='stopped'){showControl(null);return status(messages.stopped);}
      if((link && link!=='live') || s.state!=='live' || (!s.scope_hold && Math.abs(Date.now()-1000*s.at)>(s.wave===5?3000:1800))){
        showControl(s.control,null);
        if(s.state==='waiting' || (link && link!=='live')){
          zero=j1Ref=null;
        }
        const message=()=>link && link!=='live'?sharedLink(link,timeouts):
          (link==='live'?sharedLink(link)+' · ':'')+tr(link==='live' && s.state==='waiting'?
            messages.request:messages[s.state]||messages.request);
        status(()=>'AI · '+message()+(frame?' · '+tr('Last captured frame'):''));
      }else{
        if(s.count!==aiLast || selected?.source!=='ai' || selected.count!==s.count){
          const data=ScopeData.decode(s.raw);
          if(data.wave===4)data.rawVoltage=s.v_filter_off===1;
          add({data,source:'ai',label:'AI · USB',sessionLabel:s.label,count:s.count,archived:s.archived});
          aiLast=s.count;
        }
        showControl(s.control,selected?.count);
        status(()=>sharedLink('live')+(s.scope_hold?' · HOLD':'')+' · '+tr('Frame')+' '+(selected?.count??s.count)+' · '+
          tr(paused?'AI recording paused':'AI recording')+' · '+(selected?.sessionLabel||tr('Shared session')),true);
        if(!repeating){stop();status(()=>'AI · '+tr('Display paused'));return;}
      }
    }catch{
      if(!active())return;
      tools.setKey('');
      showControl(null);
      status(()=>sharedLost()+(frame?' · '+tr('Last captured frame'):''));
    }
    timer=setTimeout(()=>sharedFrame(token),160);
  }
  function receive(v){
    if(!rx || panel.hidden)return;
    try{
      const data=rx.push(v);
      if(!data)return;
      const raw=data.wave===5?btoa(String.fromCharCode(...rx.wire)):null;
      clearTimeout(deadline);rx=null;
      if(requested){
        if(!tools.match(data,requested))return fail('Settings not confirmed. Check Scope and RUN.');
        confirmSetup(true);
      }
      if(data.wave===4)data.rawVoltage=state.session.last?.v_filter_off===1;
      const item={data,source:'usb',connection,raw};
      if(data.wave===5 && state.session.last?.hold){
        stop();add(item);status('HOLD · '+tr('Last captured frame'));return;
      }
      saveFrame(item);add(item);
      if(repeating){
        status('Repeating · Displaying the last complete frame',true);
        timer=setTimeout(capture,250);
      }
      else{stop();status('');}
    }catch{fail('Invalid or incomplete scope frame.');}
  }
  function open(){
    if(!panel.hidden)return;
    closeMenu();
    showControl(null);
    document.body.classList.add('scoping');
    panel.hidden=false;
    panel.focus({preventScroll:true});
    // Keep an old example, CSV or different meter out of a live request.
    const online=!!state.device && !state.inCal;
    const pending=sharedScope()?selected?.source!=='ai':
      online && (selected?.source!=='usb' || selected.connection!==connection);
    panel.classList.toggle('waitingFrame',!!pending);
    if(sharedScope()){
      $('scopeLive').disabled=false;
      status(()=>'AI · '+tr('Waiting for USB'));
      $('scopeLive').click();
      return;
    }
    if(document.body.dataset.aiScope && state.session.shared){
      endShared(state.session.shared.lost);
      return;
    }
    const first=!history.length;
    if(first){
      if(scopeDemo)history.push(...scopeDemo.examples);
      history.push({data:ScopeData.example(),source:'demo'});
    }
    $('scopeLive').disabled=$('scopeSingle').disabled=!online;
    if(!pending)select(selected||history[0]);
    if(scopeDemo){
      if(first){
        scale.value='500';axis.value='physical';traceStyle(true);
        $('j1Zero').click();stepPage(1);
      }
      status('');return;
    }
    if(online)capture();
    else if(state.type==='shared')status('This AI session has no ADC stream. Start the recorder with --scope or use direct USB.');
    else status('Offline · Connect USB on the monitor for live captures, or open a CSV or SCP1 journal.');
  }
  function add(item){
    history.unshift(item);
    if(history.length>20 && !history[20].delay && history[20].source!=='demo')history.splice(20,1);
    select(item);
  }
  const stamp=f=>'#'+f.seq+' · '+f.ms+' '+tr('ms');
  function select(item){
    if(!repeating||item.source!=='ai')showControl(null);
    panel.classList.remove('waitingFrame');
    const raw=item.data,split=raw.tail && raw.j1Block;
    block.hidden=!raw.tail;
    block.options[0].textContent=split?'U/I · 1/'+raw.blocks:tr('First block');
    block.options[1].textContent=split?'U/I · '+tr('Measure')+' '+raw.blocks+'/'+raw.blocks:tr('Last block');
    j1Block.hidden=!split;
    // Keep an explicit start view while stepping the same file or live source.
    if(selected?.source!==item.source || selected?.connection!==item.connection ||
       (frame?.refSum>>>24)!==(raw.refSum>>>24) || (item.source==='file' && selected!==item))j1Block.value='guard';
    if(split){
      const first=raw.guardWindows.firstBlock||1;
      j1Block.options[0].textContent='J1 · Guard '+raw.j1Block+'/'+raw.blocks;
      j1Block.options[1].textContent='J1 · '+tr(first===1?'Start':'Earlier block')+' '+first+'/'+raw.blocks;
      j1Block.title=tr('J1 block')+' · Ext Volt '+raw.j1Block+'/'+raw.blocks;
    }
    const next=ScopeData.view(raw,block.value==='last',j1Block.value==='edge');
    const same=frame && config(frame)===config(next) && frame.DAC.length===next.DAC.length &&
      frame.guardSelected===next.guardSelected && frame.j1Block===next.j1Block;
    const wasSingle=frame && single();
    selected=item;frame=next;cycle=ScopeData.j1Cycle(frame);
    if(single() && !wasSingle){previousAxis=axis.value;axis.value=singleAxis;}
    if(!single() && wasSingle){singleAxis=axis.value;axis.value=previousAxis;}
    for(const option of axis.options)option.hidden=single() && !['raw','physical'].includes(option.value);
    axis.querySelector('[value=physical]').textContent=tr(single()?'Volts':'Volts and amps');
    panel.classList.toggle('oneInput',single());
    const currentUSB=item.source==='usb' && selected===history[0] && item.connection===connection;
    tools.setFrame(frame,item.source==='usb' && !currentUSB?'history':item.source,same);
    sequenceLabel();
    tripRange=ScopeData.windows(frame).J1?.range;
    windowControls();
    scopeDemo?.refresh(item);
    if(!same)zoom=mouse=drag=null;
    if(!available().some(visible))hidden.delete(available()[0]);
    frames.classList.toggle('example',item.source==='demo');
    frames.replaceChildren(...history.map((h,i)=>{
      const label=h.name?tr(h.name):h.source==='demo'?tr('Simulated · 10 Hz'):h.source==='usb'?'USB':h.label;
      const prefix=h.source==='ai'?label+' '+h.count+(h.archived===false?' · '+tr('Preview only'):''):label;
      const details=prefix+' · '+stamp(h.data);
      const option=new Option(h.file || h.source==='demo'?prefix:details,i,false,h===item);
      option.title=details;
      return option;
    }));
    frames.title=frames.selectedOptions[0]?.title||'';
    $('scopePage').hidden=!(item.file?.counts || item.file?.length>1);
    if(!$('scopePage').hidden){
      const counts=item.file.counts;
      $('scopeJump').hidden=!counts;
      if(counts)$('scopeJump').value=counts[item.index];
      $('scopePage').querySelector('span').textContent=counts?'/ '+counts.at(-1):(item.index+1)+' / '+item.file.length;
      $('scopePrev').disabled=item.index===0;
      $('scopeNext').disabled=item.index===item.file.length-1;
    }
    const f=frame,rate=f.hz/f.step;
    const signal=dc()?'V · DC':f.wave===5?'Scope · J1':ST2.modes[f.mode]+' · '+quantity(ST2.frequencies[f.fi],'Hz')+' · '+
      tr(['Sine','Pulse','Wide pulse','Probe'][f.wave]);
    const order=f.lab?' · '+(f.J1.length?'J1 → U → I':'U → I')+' · N='+f.interval:'';
    html('scopeSignal',esc(signal)+'<span>'+esc(order)+'</span>'+
      (f.guardWarn?' <strong id="scopeGuard" title="'+esc(tr('Warning at capture'))+'">! DC</strong>':''));
    const specs=f.wave===5?'400 '+tr('samples')+' · PA2 '+fmt(f.pa2,4)+' · Q15 '+f.amp:dc()?tr('32 ADC results · 256× oversampling · PA2 reference')+' '+fmt(baseline('J1')):
      [f.wave?f.amp?'DAC ±'+f.amp:tr('Pulse'):quantity(ST2.levels[f.level],'V'),quantity(f.ref,'ohm'),
       f.U.length+' '+tr('samples per channel'),number(rate/1e6>=1?rate/1e6:rate/1e3,5)+' '+tr(rate>=1e6?'MS/s':'kS/s')].join(' · ');
    txt('scopeDetails',specs);
    panel.dataset.info=signal+order+' · '+specs+(dc()?'':' · '+timeLabel(1e6/rate)+' / '+tr('sample'));
    $('scopeSignal').title=$('scopeDetails').title=panel.dataset.info;
    time.hidden=$('scopeZero').hidden=single();
    stats={};
    for(const k of available()){
      const a=f[k],mean=a.reduce((sum,v)=>sum+v,0)/a.length;
      stats[k]={min:Math.min(...a),max:Math.max(...a),mean};
    }
    update();
  }
  function update(){
    const ref=zero?.config===config(frame) && !single();
    $('scopeResetZero').hidden=!zero || single();
    $('scopeZero').querySelector('span').textContent=ref?tr('Zero')+(cycle?' U/I':'')+' #'+zero.seq:tr(cycle?'Zero U/I':'Set zero');
    styleLabel();
    const j1=j1Tools();
    const cards=$('scopeChannels'),channels=available();
    // Keep channel controls in place during repeat and demo playback.
    if(cards.dataset.channels!==channels.join('/')){
      cards.dataset.channels=channels.join('/');
      cards.replaceChildren(...channels.map(k=>{
        const button=document.createElement('button');
        button.dataset.channel=k;
        button.style.setProperty('--ink',colors[k]);
        button.onclick=()=>{
          const wasAlone=alone();
          if(hidden.has(k))hidden.delete(k);
          else if(available().some(other=>other!==k && visible(other)))hidden.add(k);
          if(sequential() && wasAlone!==alone())zoom=mouse=drag=null;
          update();
        };
        return button;
      }));
    }
    channels.forEach((k,i)=>{
      const button=cards.children[i];
      const {min,max,mean}=stats[k],delta=mean-baseline(k);
      const gain=k==='U'?frame.gu:k==='I'?frame.gi:k==='J1'?frame.jgain:null;
      button.setAttribute('aria-pressed',String(visible(k)));
      button.disabled=!eligible(k);
      button.title=tr(eligible(k)?'Show or hide trace':'Points show ADC samples only. The DAC table is hidden.');
      const label=k==='J1'?k:k+' · '+tr(names[k]);
      const info=dc()?'PA1':gain?'×'+gain:k==='DAC'?frame.DAC.length+' '+tr('points'):'';
      const rail=min===0 || max===(dc()?65535:4095);
      const difference=dc()?'Δ '+signed(delta*ScopeData.unitsPerCode(frame,k),4)+' '+tr('V'):'Δ '+signed(delta);
      const units=stats[k].units=channelUnits(k);
      button.classList.toggle('converted',!!units);
      if(single()){
        button.innerHTML=tools.summary(frame,stats[k],units);
        button.title=tr('ADC')+' · '+fmt(mean)+' · '+min+' … '+max+' · PA2 '+fmt(baseline(k),4);
        return;
      }
      if(units){
        const near=!dc() && (min<=16 || max>=4079);
        const warning=rail || near?'<em>'+tr(rail?'At rail':'Near ADC rail')+'</em>':'';
        button.innerHTML='<b>'+label+'<small>'+info+'</small></b><div class="stat"><strong>DC '+
          units.reading(mean)+'</strong><span>p-p '+units.span+'</span></div>'+
          '<div class="range"><span>'+units.range+'</span>'+warning+'</div>';
        button.title=tr('Mean')+' · '+tr('ADC')+' '+fmt(mean)+' · '+min+' … '+max+' · '+tr('Show or hide trace');
      }else if(!cycle || k!=='J1'){
        button.innerHTML='<b>'+label+'<small>'+info+'</small></b><div class="stat"><small>'+tr('Mean')+'</small><strong>'+fmt(mean)+
        '</strong><span>'+difference+'</span></div><div class="range"><span>'+min+' … '+max+'</span>'+
        (rail?'<em>'+tr('At rail')+'</em>':'')+'<span>p-p '+(max-min)+'</span></div>';
      }else{
        const unit=tr('mV'),average=tr('ADC')+' · '+tr('Mean')+' '+fmt(mean);
        const info=frame.j1Block?(quietJ1()?'Ext Volt':tr(frame.j1Index===1?'Start':'Earlier block'))+' · '+blockLabel(frame):tr('Last cycle')+' · '+cycle.n;
        const trip=tripRange && cycle.n!==tripRange[1]-tripRange[0]?
          '<span>'+tr('Trip mean')+' '+guardMv(cycle.tripMean)+' · PA2</span>':'';
        button.innerHTML='<b>J1 ×1<small>'+info+'</small></b>'+
          '<div class="stat"><strong>DC '+signed(mv(cycle.mean),1)+' '+unit+'</strong>'+
          '<span>p-p '+fmt(ScopeData.j1mv(cycle.max-cycle.min),1)+' '+unit+'</span></div>'+
          '<div class="range"><em id="j1Warning">'+j1.warning+'</em>'+
          (trip||((j1.warning?'':'<span>'+average+'</span>')+'<span>'+min+' … '+max+'</span>'))+'</div>';
        button.title=j1.source+'\n'+average+' · '+min+' … '+max+'\n'+(quietJ1()?tr('DC and p-p use the warning window.'):tr('DC and p-p use the last cycle. ADC statistics cover the full block.'));
        if(tripRange)button.title+='\n'+windowInfo();
      }
    });
    const note=dc()?[tr('PA1 hardware results, 16 counts per ADC step. ΔV uses the measured PA2 reference before calibration. Times are in milliseconds.')]:
      [tr('U and I are sequential ADC windows.'),
       frame.J1.length?'':tr('J1 is inactive in this mode.'),
       ref?tr('Δ compares each ADC mean to the saved zero.'):tr('Δ is the mean minus code 2048. Use a known zero to check offset at the tips.'),
       frame.DAC.length?tr('DAC shows the programmed table from index 0. Its phase is illustrative.'):tr('This recording has no DAC table.')];
    if(!alone() && !single() && axis.value==='physical'){
      note[2]=tr('U and I are estimates at 3.3 V using each gain and Rref. Sign follows ADC polarity.')+' '+
        (ref?tr('Zero')+' · U/I #'+zero.seq:tr('Zero')+' · U/I '+tr('ADC')+' 2048')+'.';
    }
    if(!dc() && pointsOnly)note[3]=frame.DAC.length?tr('Points show ADC samples only. The DAC table is hidden.'):'';
    if(axis.value==='fit')note.push(tr('Each trace has its own vertical scale.'));
    if(frame.tail)note.push(tr('U and I in the last block feed the meter.'));
    if(cycle){
      if(alone())note.length=0;
      if(frame.j1Block){
        note.unshift((quietJ1()?tr('DC and p-p use the warning window.'):tr('Select the Ext Volt block'))+
          ' · PA2 '+fmt(frame.pa2,4)+' · '+tr('Warning at capture')+' '+(frame.guardWarn?'ON':'OFF'));
      }else note.unshift(tr('LCR J1 ×1 ≈ 220/13 mV per code. SCP1 has no PA2 reading. DC and p-p use the last cycle of this block. Ext Volt is separate.'));
      note.unshift(j1.source+'.');
    }
    showScopeY(stats.J1?.units);
    if(frame.wave===5)note.splice(0,note.length,tr('Each frame contains 400 J1 samples. The timebase sets the hardware step. Repeat cadence is independent.'));
    if(dc())note.push(tr('This short window uses individual device timestamps. V FILTER OFF only changes the voltage monitor stream.'));
    if(tripRange)note.push(windowInfo()+'.');
    panel.dataset.note=note.filter(Boolean).join(' ');
    draw();
  }
  async function importFile(file){
    if(!file)return;
    stop();
    const id=++importId;
    try{
      if(file.size>128*1024*1024)throw Error();
      const binary=/\.hid$/i.test(file.name);
      if(binary && file.size>7040)throw Error();
      const contents=binary?btoa(String.fromCharCode(...new Uint8Array(await file.arrayBuffer()))):await file.text();
      if(id!==importId || panel.hidden)return;
      const data=binary?{length:1,at:()=>ScopeData.decode(contents)}:ScopeData.read(contents),index=data.counts?data.length-1:0,first=data.at(index);
      // Retain a single large file. History keeps the selected frame only.
      for(const h of history)if(h.source==='file')delete h.file;
      add({data:first,file:data,index,journalId:data.counts?id:null,label:file.name,source:'file'});
      status('');
    }catch{if(id===importId)fail('Cannot open this file. Select an SCP1 journal, scope CSV or 1 kHz U/I/J1 diode CSV up to 128 MB.');}
  }
  function stepPage(diff){
    const i=selected.index+diff;
    if(i<0 || i>=selected.file.length)return;
    try{
      const data=selected.file.at(i);
      Object.assign(selected,{data,index:i});select(selected);status('');
    }catch{
      if(selected.file.counts)$('scopeJump').value=selected.file.counts[selected.index];
      fail('Invalid or incomplete scope frame.');
    }
  }
  function draw(){
    if(panel.hidden || !frame)return;
    const W=canvas.clientWidth,H=canvas.clientHeight;
    if(!W || !H)return;
    const dpr=window.devicePixelRatio || 1;
    canvas.width=W*dpr;canvas.height=H*dpr;
    const ctx=canvas.getContext('2d');
    ctx.scale(dpr,dpr);
    const fit=axis.value==='fit',relative=axis.value==='delta';
    const traces=available().filter(visible);
    const j1=cycle && visible('J1')?j1Axis():null;
    const converted=traces.filter(k=>stats[k].units);
    const common=traces.filter(k=>!stats[k].units && (!j1 || k!=='J1'));
    const coded=!fit && common.length>0;
    const axisFont=(W<470 || H<175?'10px':'12px')+' Consolas, monospace';
    ctx.lineWidth=1;ctx.font=axisFont;ctx.textBaseline='middle';
    // Fit each scale to the longest label, including the minus sign and local unit.
    const gap=W<470?6:10;
    let left=gap;
    const reserve=labels=>{
      left+=Math.ceil(Math.max(...labels.map(label=>ctx.measureText(label).width)))+gap;
      return left-gap;
    };
    const codeTitle=common.length===1?common[0]:tr('Codes');
    const codeX=coded?reserve([dc()?'65535':relative?'−4095':'4095',converted.length?codeTitle:'']):0;
    const scales=converted.map(k=>{
      const {step,tick}=stats[k].units;
      const labels=Array.from({length:2*halfGrid+1},(_,i)=>number((i-halfGrid)*step/tick.scale));
      return {color:colors[k],unit:tick.unit,labels,x:reserve([tick.unit,...labels])};
    });
    if(!coded && !scales.length)left=12;
    const right=W-(j1?(W<580?60:74):19);
    const top=j1 || frame.guardSelected || scales.length?(H<175?20:24):14,bottom=H-(H<175?23:32);
    const domain=duration(),origin=alone()?at('J1',0):0;
    if(zoom && (zoom[1]>domain || zoom[0]<origin))zoom=null;
    $('scopeZoom').hidden=!zoom;
    const [start,end]=zoom||[origin,domain];
    const x=t=>left+(t-start)/(end-start)*(right-left);
    plot={left,right,start,end};
    let lo=0,hi=dc()?65535:4095;
    if(relative && common.length){
      const peak=Math.max(2,...common.flatMap(k=>[Math.abs(stats[k].min-baseline(k)),Math.abs(stats[k].max-baseline(k))]));
      hi=Math.ceil(peak*1.08);lo=-hi;
    }
    const y=(k,v)=>{
      const units=stats[k].units;
      if(units)return (bottom+top)/2-units.value(v)*(bottom-top)/(2*halfGrid*units.step);
      if(k==='J1' && j1){
        const fraction=j1.step ? 0.5+mv(v)/(8*j1.step):v/4095;
        return bottom-fraction*(bottom-top);
      }
      let min=lo,max=hi;
      if(fit){
        const {min:a,max:b}=stats[k],m=Math.max(1,(b-a)*0.1);
        min=a-m;max=b+m;
      }
      return bottom-(v-(relative?baseline(k):0)-min)/(max-min)*(bottom-top);
    };
    function line(x1,y1,x2,y2,c){
      ctx.beginPath();ctx.moveTo(x1,y1);ctx.lineTo(x2,y2);ctx.strokeStyle=c;ctx.stroke();
    }
    ctx.fillStyle='#beaedb';ctx.textAlign='right';
    const rows=(j1 || scales.length || H>=310)?2*halfGrid:4;
    const titleY=top/3;
    if(scales.length){
      ctx.font='bold '+axisFont;
      if(coded)ctx.fillText(codeTitle,codeX,titleY);
      for(const scale of scales){
        ctx.fillStyle=scale.color;
        ctx.fillText(scale.unit,scale.x,titleY);
      }
      ctx.font=axisFont;
    }
    if(j1){
      ctx.fillStyle=colors.J1;ctx.font='bold '+axisFont;
      ctx.fillText('J1 · '+tr(j1.step?'mV':'ADC'),W-8,titleY);
      ctx.font=axisFont;
    }
    for(let i=0;i<=rows;i++){
      const p=bottom-(bottom-top)*i/rows;
      line(left,p,right,p,'#30244a');
      if((bottom-top)/rows<15 && i%2)continue;
      if((bottom-top)<52 && i%(rows/2))continue;
      ctx.fillStyle='#beaedb';
      if(coded)ctx.fillText(String(Math.round(lo+i/rows*(hi-lo))),codeX,p);
      for(const scale of scales){
        ctx.fillStyle=scale.color;
        ctx.fillText(scale.labels[i],scale.x,p);
      }
      if(j1){
        line(right,p,right+5,p,colors.J1);
        ctx.fillStyle=colors.J1;
        ctx.fillText(j1.step?signed((i-4)*j1.step,0):String(Math.round(i*4095/8)),W-8,p);
      }
    }
    ctx.fillStyle='#beaedb';
    const cols=frame.wave===5 && !zoom?10:[10,8,5,4,2,1].find(n=>n*82<=right-left)||1;
    const ms=end>=1000,unit=ms?1000:1;
    for(let i=0;i<=cols;i++){
      const t=start+i/cols*(end-start),p=x(t);
      line(p,top,p,bottom,'#33254d');
      if(i>0 && i!==cols && (i%Math.max(1,Math.ceil(cols*67/(right-left))) || right-p<65))continue;
      ctx.textAlign=i===cols?'right':i===0?'left':'center';
      ctx.fillText(number(t/unit,5)+(i===cols?' '+tr(ms?'ms':'µs'):''),p,bottom+(H<175?14:17));
    }
    const offset=sampleOffset('J1');
    const guard=tripVisible && tripRange;
    if(guard && at('J1',guard[0])<end && at('J1',guard[1])>start){
      const label='J1 · '+tr('Trip window')+' '+rangeLabel(guard);
      if(ctx.measureText(label).width+8<right-left){
        ctx.fillStyle=colors.J1;ctx.textAlign='center';
        ctx.fillText(label,(left+right)/2,titleY);
      }
    }
    ctx.save();ctx.beginPath();ctx.rect(left,top-3,right-left,bottom-top+6);ctx.clip();
    if(converted.length)line(left,(bottom+top)/2,right,(bottom+top)/2,'#aea5cb80');
    if(!fit){
      ctx.setLineDash([6,5]);
      for(const k of common){
        const p=y(k,baseline(k));
        line(left,p,right,p,'#ada2cd80');
        if(!relative && !zero)break;
      }
      ctx.setLineDash([]);
    }
    if(!single()){
      const period=1e6/ST2.frequencies[frame.fi];
      const windows=alone()?['J1']:sequential()?available().filter(k=>k!=='DAC'):['U'];
      for(const k of windows){
        const t=at(k,sampleOffset(k)),until=at(k,sampleOffset(k)+frame[k].length);
        if(sequential()){
          ctx.fillStyle=colors[k]+'0c';
          ctx.fillRect(x(t),top,x(until)-x(t),bottom-top);
        }
        for(let j=1;j*period<until-t-1e-6;j++){
          const p=x(t+j*period);
          line(p,top,p,bottom,'#705789');
        }
      }
    }
    if(guard){
      const a=x(at('J1',guard[0])),b=x(at('J1',guard[1]));
      if(a<right && b>left){
        ctx.fillStyle=colors.J1+'10';ctx.strokeStyle=colors.J1+'cb';
        ctx.fillRect(a,top+2,b-a,bottom-top-4);
        ctx.strokeRect(a,top+2,b-a,bottom-top-4);
      }
    }
    if(j1){
      const y0=y('J1',midpoint()),avg=y('J1',cycle.mean);
      line(left,y0,right,y0,colors.J1+'ac');
      ctx.setLineDash([6,5]);
      if(at('J1',400)>start && at('J1',offset)<end)line(Math.max(left,x(at('J1',offset))),avg,Math.min(right,x(at('J1',400))),avg,colors.J1);
      ctx.setLineDash([]);
    }
    const pos=mouse??(start+end)/2;
    // At the right boundary the next block has not been captured.
    const last=dc()?end:Math.min(end,domain-frame.step*1e6/frame.hz);
    const cursor=Math.min(end,Math.max(start,snapCursor(Math.min(last,Math.max(start,pos)),traces)));
    const read=[];
    // The exported DAC table describes the nominal sine, not the held
    // voltage in the pause. Do not extend it across missing DMA blocks.
    const showDrive=t=>(!frame.j1Block && !frame.aux) || !sequential() ||
      (t>=at('U',0) && t<at('U',400)) || (t>=at('I',0) && t<at('I',400));
    for(const k of traces.slice().reverse()){
      const data=frame[k],dac=k==='DAC';
      const skip=sampleOffset(k);
      const n=dac?Math.ceil(domain*frame.hz/1e6/frame.dacStep):data.length+skip;
      const dt=dc()?0:at(k,1)-at(k,0);
      if(!dc() && (at(k,0)>end || at(k,n)<start))continue;
      const first=dc()?0:Math.max(skip,Math.floor((start-at(k,0))/dt)-1);
      const last=dc()?n:Math.min(n,Math.ceil((end-at(k,0))/dt)+2);
      ctx.beginPath();ctx.strokeStyle=colors[k];ctx.lineWidth=dac?1.3:1.9;ctx.lineJoin='round';
      if(dac){ctx.globalAlpha=.78;ctx.setLineDash([5,4]);}
      const spacing=x(dt)-x(0);
      const dots=pointsOnly || dc() || spacing>6;
      const radius=dc()?2.3:Math.min(2.6,Math.max(.85,spacing*.36));
      if(dots)ctx.fillStyle=colors[k];
      let penDown=false;
      for(let i=first;i<last;i++){
        if(dac && !showDrive(at(k,i))){penDown=false;continue;}
        const a=x(at(k,i)),b=y(k,data[(i-skip)%data.length]);
        if(!pointsOnly){
          if(!penDown)ctx.moveTo(a,b);else ctx.lineTo(a,b);
          penDown=true;
          if(dac)ctx.lineTo(x(at(k,i+1)),b);
        }
        if(pointsOnly){
          ctx.moveTo(a+radius,b);ctx.arc(a,b,radius,0,Math.PI*2);
        }else if(dots)ctx.fillRect(a-1.6,b-1.6,3.2,3.2);
      }
      if(pointsOnly)ctx.fill();else ctx.stroke();
      ctx.setLineDash([]);ctx.globalAlpha=1;
      if(dac && !showDrive(cursor))continue;
      if(cursor<at(k,skip) || (!dc() && cursor>=at(k,n)))continue;
      let j=0;
      if(dc()){
        for(let i=1;i<n;i++)if(Math.abs(at(k,i)-cursor)<Math.abs(at(k,j)-cursor))j=i;
      }else j=Math.min(n-1,(dac?Math.floor:Math.round)((cursor-at(k,0))/dt+1e-8));
      if(j<skip)continue;
      const code=data[(j-skip)%data.length];
      ctx.fillStyle=colors[k];ctx.beginPath();ctx.arc(x(at(k,j)),y(k,code),3.7,0,Math.PI*2);ctx.fill();
      const value=stats[k].units?stats[k].units.reading(code):
        (k==='J1' && j1?.step)?signed(mv(code),1)+' '+tr('mV'):
        relative && !dac && !(k==='J1' && j1)?signed(code-baseline(k)):String(code);
      read.unshift({k,index:dac?j%data.length:j,code,value});
    }
    ctx.lineWidth=1;line(x(cursor),top,x(cursor),bottom,'#ece3ff99');
    if(single())tools.overlay(ctx,x,top,bottom,start,end,line);
    if(drag!=null){
      ctx.fillStyle='#78deff25';ctx.fillRect(x(drag),top,x(cursor)-x(drag),bottom-top);
    }
    ctx.restore();
    showCursor(cursor,read);
  }
  function snapCursor(t,traces){
    if(dc()){
      let nearest=0;
      for(let i=1;i<frame.times.length;i++)if(Math.abs(at('J1',i)-t)<Math.abs(at('J1',nearest)-t))nearest=i;
      return at('J1',nearest);
    }
    // Aligned windows share the sample index. In acquisition order exactly
    // one ADC window can be active, and there may be gaps between windows.
    const dt=frame.step*1e6/frame.hz;
    for(const k of traces){
      const size=sampleOffset(k)+frame[k].length;
      if(k==='DAC' || t<at(k,sampleOffset(k)) || t>=at(k,size))continue;
      return at(k,Math.min(size-1,Math.round((t-at(k,0))/dt)));
    }
    return t;
  }
  function showCursor(t,read){
    const labels=[],parts=[];
    function add(value,description,k='',cls=''){
      labels.push(description);
      parts.push('<span class="'+cls+'"'+(k?' data-channel="'+k+'" style="color:'+colors[k]+'"':'')+
        ' title="'+esc(description)+'">'+esc(value)+'</span>');
    }
    add(timeLabel(t),timeLabel(t),'','readTime');
    const adc=read.find(sample=>sample.k!=='DAC');
    if(adc)add('#'+adc.index,tr('ADC sample')+' '+adc.index,'','readIndex');
    for(const {k,index,code,value} of read){
      if(k==='DAC')add('#'+index,tr('DAC table index')+' '+index,k,'readIndex');
      const raw=value===String(code)?'':' · '+tr('ADC')+' '+code;
      add(value,k+' · '+value+raw,k,'readValue');
    }
    if(single()){
      const delta=tools.delta(stats.J1.units);
      if(delta)add(delta,delta,'','scopeDelta');
    }
    html('scopeRead',parts.join(''));
    $('scopeRead').setAttribute('aria-label',labels.join(', '));
  }
  function position(e){
    const {left,right,start,end}=plot;
    const p=e.clientX-canvas.getBoundingClientRect().left;
    return start+(end-start)*Math.min(1,Math.max(0,(p-left)/(right-left)));
  }
  function resetZoom(){zoom=mouse=drag=null;draw();}
  canvas.onpointerdown=e=>{
    if(e.button)return;
    canvas.setPointerCapture(e.pointerId);mouse=position(e);
    if(single() && tools.grab(mouse,12*(plot.end-plot.start)/(plot.right-plot.left)))return;
    drag=mouse;draw();
  };
  canvas.onpointermove=e=>{mouse=position(e);if(!tools.move(mouse))draw();};
  canvas.onpointerup=e=>{
    if(tools.release() || drag==null)return;
    mouse=position(e);
    const span=Math.abs(mouse-drag);
    if(span>(plot.end-plot.start)*.02 && span>=(dc()?1000:frame.step*2e6/frame.hz)){
      const ends=[Math.min(drag,mouse),Math.max(drag,mouse)];
      const target=single()?ends.map(t=>at('J1',tools.nearest(t))):ends;
      if(target[0]<target[1])zoom=target;
      mouse=null;
    }
    drag=null;draw();
  };
  canvas.onpointercancel=()=>{tools.release();drag=null;draw();};
  canvas.ondblclick=resetZoom;
  canvas.onkeydown=e=>{
    if(!['ArrowLeft','ArrowRight'].includes(e.key))return;
    e.preventDefault();
    const t=mouse??(plot.end+plot.start)/2,dir=e.key==='ArrowLeft'?-1:1;
    mouse=dc()?(frame.times.map(v=>v*1000)[dir<0?'findLast':'find'](v=>(v-t)*dir>0)??t):t+dir*frame.step*1e6/frame.hz;
    mouse=Math.min(plot.end,Math.max(plot.start,mouse));draw();
  };
  new ResizeObserver(()=>requestAnimationFrame(draw)).observe(canvas);
  frames.onchange=()=>{importId++;stop();status('');select(history[Number(frames.value)]);};
  $('scopeZero').onclick=()=>{
    zero={config:config(frame),seq:frame.seq,means:Object.fromEntries(available().map(k=>[k,stats[k].mean]))};
    update();
  };
  $('scopeResetZero').onclick=()=>{zero=null;update();};
  $('scopeZoom').onclick=resetZoom;
  time.onchange=resetZoom;
  axis.onchange=update;
  scopeY.onchange=update;
  $('scopeStyle').onclick=()=>traceStyle(!pointsOnly);
  block.onchange=j1Block.onchange=()=>{if(selected)select(selected);};
  $('scopeJump').onfocus=()=>scopeDemo?.pause(selected);
  $('scopeJump').onchange=e=>{
    const counts=selected.file.counts,i=counts.indexOf(Number(e.target.value));
    if(i>=0)stepPage(i-selected.index);
    else{e.target.value=counts[selected.index];status('Frame number not found.');}
  };
  scale.onchange=()=>{hidden.delete('J1');update();};
  $('j1Zero').onclick=()=>{
    if(!cycle || cycle.clipped)return;
    const id=selected.file?.counts?.[selected.index]??selected.count??frame.seq;
    j1Ref={source:sourceId(),code:cycle.mean,id,block:frame.j1Block?'J1 '+blockLabel(frame):frame.tail?(frame.last?'Last block':'First block'):null};
    hidden.delete('J1');update();
  };
  $('j1Clear').onclick=()=>{j1Ref=null;update();};
  $('scopePrev').onclick=()=>{scopeDemo?.pause(selected);stepPage(-1);};
  $('scopeNext').onclick=()=>{scopeDemo?.pause(selected);stepPage(1);};
  $('scopeImport').onclick=()=>{scopeDemo?.pause(selected);$('scopeFile').click();};
  $('scopeFile').onchange=e=>{importFile(e.target.files[0]);e.target.value='';};
  $('scopeExport').onclick=()=>download('ST2_Scope_'+(selected.delay?selected.source.toUpperCase()+'_':selected.source==='demo'?'EXAMPLE_':'')+frame.seq+'.csv',ScopeData.csv(selected.data),'text/csv');
  $('scopeSingle').onclick=capture;
  $('scopeLive').onclick=()=>{
    if(scopeDemo)return scopeDemo.toggle(selected,stepPage);
    if(repeating){stop();status(sharedScope()?()=>'AI · '+tr('Display paused'):'');return;}
    repeating=true;
    $('scopeLive').setAttribute('aria-pressed','true');
    capture();
  };
  $('openScope').onclick=$('diagScope').onclick=open;
  function close(){
    if(panel.hidden)return;
    stop();importId++;drag=null;
    panel.hidden=true;
    document.body.classList.remove('scoping');
    go('monitor');
    $('openScope').focus({preventScroll:true});
  }
  $('scopeClose').onclick=close;
  if(document.body.dataset.aiScope)queueMicrotask(open);
  function relabel(){
    const ctrl=lastControl;
    if(selected && !panel.classList.contains('waitingFrame'))select(selected);
    if(ctrl)showControl(...ctrl);
    status(lastMessage,$('scopeStatus').classList.contains('busy'));
  }
  return {open,close,detached,receive,refreshControl:tools.enable,importFile,relabel,reviewing,endShared,syncShared};
})();
