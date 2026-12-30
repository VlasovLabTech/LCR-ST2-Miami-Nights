/* One input, two distinct sampling plans. All time positions are in µs. */
function singleScopeTools(onSetup,redraw,visibleRange){
  const selects=['scopeDiv','scopeGain','scopeTrigger'].map($);
  const apply=$('scopeApply'),feedback=$('scopeFeedback'),compare=$('scopeCursors');
  const profile=f=>[f.div,f.gu,f.trigger];
  let f,source='',draft=false,language,marks=null,anchor=null,key='',pending=false;
  const values=()=>selects.map(el=>Number(el.value));
  const options=(el,items,label)=>el.replaceChildren(...items.map(i=>new Option(label(i),i)));
  const at=i=>ScopeData.time(f,'J1',i);
  const formatTime=t=>number(t>=1000?t/1000:t,7)+' '+tr(t>=1000?'ms':'µs');
  const physical=v=>(v-(f.wave===5?f.pa2:f.refSum/20))*ScopeData.unitsPerCode(f,'J1');
  const match=(frame,requested)=>frame.wave===5 && profile(frame).every((v,i)=>requested[i]===[255,0,255][i] || requested[i]===v);
  function message(label=''){
    feedback.hidden=!label;
    feedback.textContent=tr(label);
    feedback.dataset.message=label;
  }
  function enable(){
    const row=state.session?.last;
    const direct=source==='usb' && state.type==='usb' && !!state.device && !state.inCal &&
      row?.page==='SCOPE' && !row.sleep && !row.hold && Date.now()-state.lastPacket<1500;
    const writable=f?.wave===5 && !pending && (direct || source==='ai' && !!key);
    for(const el of selects)el.disabled=!writable;
    apply.disabled=!writable || !draft;
    return writable;
  }
  function setFrame(frame,origin,same){
    if(source!==origin || f?.wave!==frame.wave){
      draft=false;message();
    }
    f=frame;source=origin;
    const single=f.wave===5 || f.wave===4;
    if(!pending && draft && f.wave===5 && match(f,values())){draft=false;message();}
    if(!same || !single){marks=anchor=null;compare.setAttribute('aria-pressed','false');}
    compare.hidden=!single;
    $('scopeProfile').hidden=f.wave!==5 || !['ai','usb'].includes(source);
    if(f.wave!==5)return;
    const next=draft?values():profile(f);
    if(language!==lang){
      options(selects[0],ST2.divUs.map((_,i)=>i),divLabel);
      options(selects[1],ST2.gains,i=>'J1 ×'+i);
      options(selects[2],[0,1,2],i=>['','↗ ','↘ '][i]+triggerLabel(i));
      language=lang;message(feedback.dataset.message);
    }
    selects.forEach((el,i)=>{if(Number(el.value)!==next[i])el.value=next[i];});
    enable();
  }
  for(const el of selects)el.onchange=()=>{
    draft=values().some((v,i)=>profile(f)[i]!==v);
    message();enable();
  };
  apply.onclick=()=>{
    if(!enable() || !draft || !ST2.profile(...values()))return;
    const requested=values().map((v,i)=>profile(f)[i]===v?[255,0,255][i]:v);
    pending=true;enable();message('Waiting for the new window…');
    onSetup(requested,key);
  };
  function complete(ok,reason){
    pending=false;draft=false;
    if(f?.wave===5)selects.forEach((el,i)=>el.value=profile(f)[i]);
    message(ok?'Settings confirmed by the frame':reason||'Settings not confirmed. Check Scope and RUN.');
    enable();
  }
  function summary(frame,stats,units){
    const t5=frame.wave===5;
    const range=frame.flags&1?tr('Clipping')+' · CLIP':t5?tr('ADC OK'):'';
    const frequency=ScopeData.signalHz(f,stats.min,stats.max);
    const status=t5?[triggerLabel(frame.trigger),frame.trigger?(frame.flags&2?tr('Locked')+' #100':tr('No edge · free run')):'',range].filter(Boolean).join(' · '):
      [tr('Short window'),frame.rawVoltage?'V FILTER OFF':''].filter(Boolean).join(' · ');
    const step=t5?frame.step/144:0;
    const timing=t5?divLabel(frame.div)+' · Fs '+quantity(frame.hz/frame.step,'Hz',6)+' · Δt '+formatTime(step):
      '32 '+tr('samples')+' · '+formatTime(at(31))+' · '+tr('Device timestamps');
    const codes=f.J1;
    const rms=Math.sqrt(codes.reduce((s,v)=>s+(units?physical(v):v)**2,0)/codes.length);
    const value=v=>units?quantity(physical(v),'V',5):number(v,6);
    const span=stats.max-stats.min;
    const cell=(title,text,cls='')=>'<span class="'+cls+'"><small>'+esc(title)+'</small><strong>'+esc(text)+'</strong></span>';
    return cell('J1'+(t5?' ×'+f.gu:'')+' · '+tr('Mean')+(frequency?' · ƒ '+quantity(frequency,'Hz',5):''),value(stats.mean),'singleMean')+
      cell('p-p · RMS',(units?quantity(span*ScopeData.unitsPerCode(f,'J1'),'V'):span)+' · '+(units?quantity(rms,'V'):number(rms,5)))+
      cell(tr('Min.')+' / '+tr('Max.'),value(stats.min)+' … '+value(stats.max))+
      cell(timing,status,frame.flags&1?'singleClip':'singleTiming');
  }
  function nearest(t){
    if(f.wave===5)return Math.min(399,Math.max(0,Math.round(t/(f.step/144))));
    return f.times.reduce((best,_,i)=>Math.abs(at(i)-t)<Math.abs(at(best)-t)?i:best,0);
  }
  compare.onclick=()=>{
    const {start,end}=visibleRange();
    marks=marks?null:[nearest(start+(end-start)*.2),nearest(start+(end-start)*.8)];
    compare.setAttribute('aria-pressed',String(!!marks));anchor=null;redraw();
  };
  function grab(t,threshold){
    if(!marks)return false;
    const distances=marks.map(i=>Math.abs(t-at(i)));
    if(Math.min(...distances)>threshold)return false;
    anchor=distances.indexOf(Math.min(...distances));return true;
  }
  function move(t){
    if(anchor==null)return false;
    marks[anchor]=nearest(t);redraw();return true;
  }
  function release(){const active=anchor!=null;anchor=null;return active;}
  function overlay(ctx,x,top,bottom,start,end,line){
    const tick=(i,label,color)=>{
      const t=at(i);
      if(t<start || t>end)return;
      const p=x(t);
      line(p,top,p,bottom,color);
      ctx.fillStyle=color;ctx.textAlign=t>(start+end)/2?'right':'left';
      ctx.fillText(label,p+(ctx.textAlign==='right'?-4:4),label==='T'?bottom-10:top+10);
    };
    if(f.wave===5 && f.flags&2)tick(f.position,'T','#80f4bb');
    if(marks){
      tick(marks[0],'A','#58ebff');tick(marks[1],'B','#ff6eab');
    }
  }
  function delta(units){
    if(!marks)return '';
    const [a,b]=marks,dt=at(b)-at(a),d=f.J1[b]-f.J1[a];
    const v=units?quantity(d*ScopeData.unitsPerCode(f,'J1'),'V',5):d+' '+tr('ADC');
    return 'A #'+a+' · B #'+b+' · Δt '+(dt<0?'−':'')+formatTime(Math.abs(dt))+
      ' · Δ '+v+(dt?' · 1/|Δt| '+quantity(1e6/Math.abs(dt),'Hz',5):'');
  }
  return {setFrame,summary,match,complete,enable,grab,move,release,overlay,delta,nearest,
    setKey(value){key=value;enable();},
    cancel(){pending=draft=false;key='';message();enable();}};
}
