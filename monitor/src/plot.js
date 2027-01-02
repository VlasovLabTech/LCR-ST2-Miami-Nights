/* Time plot. Draw in CSS pixels, keep the exported canvas at device resolution. */
const plot = (() => {
  const canvas=document.getElementById('plot'), ctx=canvas.getContext('2d');
  const tip=document.getElementById('tooltip');
  const colors=['#58ebff','#ff699f'], gold='#ffdc69';
  let geometry, hover=null, drag=null, anchor=null;
  const opts={seconds:60,a:'value',b:'auto',sweepHz:100000,cursors:[],mean:false,grid:true,marks:true,
    fixed:null,reference:null,zoom:null,configKey:''};
  const bounds=(x,l,h)=>Math.max(l,Math.min(x,h));
  function reset() {
    Object.assign(opts,{a:'value',b:'auto',cursors:[],zoom:null,fixed:null,reference:null,configKey:''});
    hover=drag=anchor=null;
    tip.hidden=true;
  }
  let regularWindow=opts.seconds;
  function choose(r) {
    const choices=channels(r);
    const key=[r.page,currentMode(r),modeUnit(r),r.v_filter_off,r.trend_s].join('/');
    if(opts.configKey!==key) {
      if(opts.seconds!==2)regularWindow=opts.seconds;
      reset();opts.configKey=key;
      opts.seconds=r.v_filter_off || r.trend_s===2?2:regularWindow;
    }
    const a=choices.find(x=>x.key===opts.a) || choices[0];
    const secondary=currentMode(r)==='R'?'X_ohm':choices[1]?.key==='battery_mV'?null:choices[1]?.key;
    const b=choices.find(x=>x.key===(opts.b==='auto'?secondary:opts.b) && x.key!==a.key);
    return [a,b].filter(Boolean);
  }
  function makeAxis(ch,vs,id,dual,active=null) {
    const s=stats(vs);
    const unit=scaleFor(s.n?Math.max(Math.abs(s.max),Math.abs(s.min)):0,ch.unit);
    const span=(s.span || Math.abs(s.mean||0)*0.004 || 1)* (dual?2.16:1.35);
    const pos=dual?(id?0.68:0.32):0.5;
    let high=(s.mean||0)+span*pos,low=high-span;
    if(s.n) {high=Math.max(high,s.max+span*0.055);low=Math.min(low,s.min-span*0.055);}
    if (id===0 && opts.fixed) [low,high]=opts.fixed;
    // Scale all visible strokes together, count only comparable readings.
    const summary=active?stats(vs.filter((_,i)=>active[i])):s;
    return {ch,low,high,...unit,s:summary,total:s.n,vs,color:colors[id]};
  }
  function tickText(v,diff) {
    const p=bounds(1-Math.floor(Math.log10(Math.abs(diff)||1)),0,7);
    if(Math.abs(v)>=1e5 || diff<1e-6) return number(v,5);
    return v.toFixed(p).replace('.',decimal()).replace(/^-0([,.]0+)?$/,'0');
  }
  function render(s,r,paused) {
    const rect=canvas.getBoundingClientRect(),width=Math.round(rect.width),height=Math.round(rect.height);
    if(width<32 || height<32) return;
    const dpr=Math.max(1,window.devicePixelRatio || 1);
    if (canvas.width!==Math.round(width*dpr)||canvas.height!==Math.round(height*dpr)) {
      canvas.width=Math.round(width*dpr);canvas.height=Math.round(height*dpr);
    }
    ctx.setTransform(dpr,0,0,dpr,0,0);
    const chosen=choose(r);
    const end=opts.zoom?.[1]??r.t;
    const first=r.track??r.series;
    const start=opts.zoom?.[0]??Math.max(0,Math.min(end-1000,s.rows[first].t),opts.seconds?end-opts.seconds*1000:0);
    const stop=Math.max(end,start+1);
    let from=Math.max(first,s.atTime(start));
    const until=s.throughTime(end,r.i),sweep=r.page==='SWEEP';
    if(sweep) {
      let key=null;
      for(let i=until;i>=from;i--) {
        const row=s.rows[i];
        if(row.frequency_Hz!==opts.sweepHz || !dataOnly(row)) continue;
        if(!key) key=seriesKey(row);
        else if(key!==seriesKey(row)) {from=i+1;break;}
      }
    }
    const data=[];
    let gap=true,mixed=false;
    for(let i=from;i<=until;i++) {
      const row=s.rows[i];
      if(row.t>stop) break;
      if(r.track!=null && row.track!==r.track)continue;
      if(row.gap) gap=true;
      if(sweep && row.frequency_Hz!==opts.sweepHz) continue;
      if(row.status!=='OK' || row.hold || row.sleep) gap=true;
      if(!dataOnly(row)) continue;
      const active=r.track==null || row.profile===r.profile;
      if(!active)mixed=true;
      data.push({row,active,breakBefore:gap || row.stroke});gap=false;
    }
    const active=mixed?data.map(p=>p.active):null;
    const axes=chosen.map((ch,id)=>makeAxis(ch,data.map(p=>valueOf(p.row,ch.key)),id,chosen.length>1,active));
    if(!opts.fixed && axes.length===2 && chosen.some(c=>c.key==='raw_V') && chosen.some(c=>c.key==='value')) {
      const {low,high}=makeAxis(chosen[0],axes[0].vs.concat(axes[1].vs),0,false);
      axes.forEach(a=>Object.assign(a,{low,high}));
    }
    const small=width<590, font=small?11:13, yTicks=height<230?4:6;
    ctx.font=font+'px Consolas, monospace';
    for (const axis of axes) {
      const step=(axis.high-axis.low)/axis.scale/yTicks;
      axis.labels=Array.from({length:yTicks+1},(_,i)=>tickText(axis.high/axis.scale-step*i,step));
      axis.width=Math.max(...axis.labels.map(t=>ctx.measureText(t).width))+ (small?8:15);
    }
    const l=Math.round(Math.min(width*0.23,axes[0].width))+0.5;
    const right=Math.round(width-Math.min(width*0.23,axes[1]?.width||13))-0.5;
    const top=13.5, bottom=height-34.5;
    const x=t=>l+(t-start)/(stop-start)*(right-l);
    const time=p=>start+(stop-start)*(p-l)/(right-l);
    const y=(axis,v)=>bottom-(v-axis.low)/(axis.high-axis.low)*(bottom-top);
    const slots=Math.max(2,Math.floor((right-l)/(small?77:92)));
    const xticks=[12,10,6,5,4,3,2].find(i=>i<=slots);
    geometry={s,r,paused,axes,data,first,mixed,top,bottom,l,right,width,height,x,y,time,start,stop,font,xticks,yTicks};
    paint();
    return geometry;
  }
  function line(a,b,c,d,stroke,w=1,dash=[]) {
    ctx.beginPath();ctx.setLineDash(dash);ctx.strokeStyle=stroke;ctx.lineWidth=w;
    ctx.moveTo(a,b);ctx.lineTo(c,d);ctx.stroke();ctx.setLineDash([]);
  }
  function dot(x,y,c,size=3) {
    ctx.beginPath();ctx.fillStyle=c;ctx.arc(x,y,size,0,Math.PI*2);ctx.fill();
  }
  function text(t,x,y,color,align='center',max=1e4) {
    ctx.textAlign=align;ctx.fillStyle=color;ctx.textBaseline='middle';ctx.fillText(t,x,y,max);
  }
  function nearest(t) {
    const {data}=geometry;
    if(!data.length) return null;
    let l=0,h=data.length-1;
    while(l<h) {
      const mid=(l+h)>>1;
      if(data[mid].row.t<t) l=mid+1; else h=mid;
    }
    if(l && t-data[l-1].row.t<data[l].row.t-t) l--;
    return data[l].row;
  }
  function trace(axis) {
    const {data,x,y,top,bottom,l,right,font}=geometry;
    const c=axis.color;
    const area=ctx.createLinearGradient(0,top,0,bottom);
    area.addColorStop(0,c+'20');area.addColorStop(1,c+'01');
    ctx.save();ctx.beginPath();ctx.rect(l-1,top,right-l+2,bottom-top);ctx.clip();
    ctx.strokeStyle=c;ctx.lineWidth=1.65;ctx.lineJoin='round';
    let count=0,x0=0,end;
    function finish() {
      if(count===1) dot(end.x,end.y,c,2.5);
      if(count>1) {
        ctx.stroke();
        ctx.lineTo(end.x,bottom);ctx.lineTo(x0,bottom);ctx.closePath();
        ctx.fillStyle=area;ctx.fill();
      }
      count=0;
    }
    // Long traces retain extrema for each x pixel in chronological order.
    let bucket=[],px=-1;
    function flush() {
      if (!bucket.length) return;
      let points=bucket;
      if (bucket.length>4) {
        let min=0,max=0;
        for(let i=1;i<bucket.length;i++) {
          if(bucket[i].y<bucket[min].y) min=i;
          if(bucket[i].y>bucket[max].y) max=i;
        }
        points=[...new Set([0,min,max,bucket.length-1])].sort((a,b)=>a-b).map(i=>bucket[i]);
      }
      for(const point of points) {
        if(!count) {ctx.beginPath();ctx.moveTo(point.x,point.y);x0=point.x;}
        else ctx.lineTo(point.x,point.y);
        end=point; count++;
      }
      bucket=[];
    }
    for(let i=0;i<data.length;i++) {
      const p=data[i], v=axis.vs[i];
      if(p.breakBefore || !finite(v)) {flush();finish();}
      if(!finite(v)) continue;
      if(!count && !bucket.length)ctx.globalAlpha=p.active?1:.55;
      const xx=x(p.row.t),bin=Math.floor(xx);
      if(bin!==px) flush();
      px=bin; bucket.push({x:xx,y:y(axis,v)});
    }
    flush();finish();
    ctx.globalAlpha=1;
    // Only stamp received samples. A missing raw-V publication breaks the path.
    if(geometry.r.v_filter_off && data.length*3<right-l){
      data.forEach((p,i)=>{if(finite(axis.vs[i]))dot(x(p.row.t),y(axis,axis.vs[i]),c,1.9);});
    }
    if (opts.mean && axis.s.n) {
      const pos=y(axis,axis.s.mean);
      if(!geometry.mixed)line(l,pos,right,pos,c+'af',1,[6,6]);
      else {
        let start=null;
        for(let i=0;i<data.length;i++){
          if(!data[i].active || !finite(axis.vs[i]))continue;
          const here=x(data[i].row.t);
          start??=here;
          if(!data[i+1] || data[i+1].breakBefore || !finite(axis.vs[i+1])){
            line(start,pos,Math.max(here,start+2),pos,c+'af',1,[6,6]);start=null;
          }
        }
      }
    }
    ctx.restore();
    if(end && end.y>=top && end.y<=bottom) {
      dot(end.x,end.y,c+'33',7);dot(end.x,end.y,c,3.5);
    }
  }
  function paint() {
    if(!geometry) return;
    const {s,r,data,axes,top,bottom,l,right,width,height,x,y,start,stop,time,xticks,yTicks,font}=geometry;
    ctx.fillStyle='#1b1234';ctx.fillRect(0,0,width,height);
    ctx.font=font+'px Consolas,monospace';
    ctx.fillStyle='#100c23';ctx.fillRect(l,top,right-l,bottom-top);
    for(let i=0;i<=yTicks;i++) {
      const yy=Math.round(top+(bottom-top)*i/yTicks-0.5)+0.5;
      if(opts.grid || i===0 || i===yTicks) line(l,yy,right,yy,'#38285a');
      axes.forEach((axis,j)=>{
        if(axis.total) text(axis.labels[i],j?width-1:0,yy,axis.color,j?'right':'left',(j?width-right:l)-6);
      });
    }
    for(let i=0;i<=xticks;i++) {
      const xx=Math.round(l+(right-l)*i/xticks-0.5)+0.5;
      if(opts.grid || i===0 || i===xticks) line(xx,top,xx,bottom,'#38285a');
      const t=start+(stop-start)*i/xticks;
      text(clock(t,stop-start<16000?stop-start<1000?3:1:0),xx,bottom+20,'#b6a8d1',
        !i && l<32?'left':i===xticks && width-right<32?'right':'center',(right-l)/xticks-3);
    }
    if(opts.reference && axes[0].s.n) {
      const {base,tolerance}=opts.reference, delta=Math.abs(base)*tolerance/100;
      const high=bounds(y(axes[0],base+delta),top,bottom);
      const low=bounds(y(axes[0],base-delta),top,bottom);
      if(delta>0) {
        ctx.fillStyle='#82dba610';ctx.fillRect(l,high,right-l,low-high);
        for(const v of [high,low]) if(v>top && v<bottom) line(l,v,right,v,'#73e5ad95',1,[4,4]);
      }
      const baseline=y(axes[0],base);
      if(baseline>=top && baseline<=bottom) line(l,baseline,right,baseline,gold,1.3,[7,4]);
    }
    axes.forEach(trace);
    if(opts.marks) {
      const marks=[...s.notes.map(i=>({i,note:true})),...s.events.filter(e=>e.trigger)];
      let last=-100;
      for(const m of marks) {
        const row=s.rows[m.i];
        if(row.i<geometry.first || row.i>r.i || row.t<start || row.t>stop) continue;
        const xx=x(row.t);
        if(!m.note && Math.abs(xx-last)<6) continue;
        last=xx;
        line(xx,top,xx,bottom,gold+'c0',1,[4,4]);
        if(m.note) {ctx.fillStyle=gold;ctx.fillRect(xx,top,10,7);}
        else dot(xx,top+2,gold,3);
      }
    }
    if(!axes[0].total && !axes[1]?.total) {
      ctx.font='14px "Segoe UI",sans-serif';
      text(tr('No new samples in this interval'),(l+right)/2,(top+bottom)/2,'#c9b9de','center',right-l-14);
    }
    tip.hidden=true;
    if (drag && Math.abs(drag.x-drag.start)>4 && !opts.cursors.length) {
      ctx.fillStyle='#58ebff25';ctx.fillRect(drag.start,top,drag.x-drag.start,bottom-top);
    }
    opts.cursors.forEach((i,j)=>{
      const row=s.rows[i];
      if(!row || row.i>r.i || row.t<start || row.t>stop) return;
      const xx=x(row.t);
      line(xx,top,xx,bottom,gold,1);
      ctx.fillStyle=gold;ctx.fillRect(xx-9,top-11,18,18);text(j?'B':'A',xx,top-2,'#171821');
    });
    if(!hover || !data.length) return;
    const row=nearest(time(hover.x)), xx=x(row.t);
    line(xx,top,xx,bottom,'#c7cbd4',1,[4,4]);
    const html=['<div>'+clock(row.t,3)+'</div>'];
    if(geometry.mixed)html.push('<div>'+esc(profileLabel(row))+'</div>');
    axes.forEach((axis,i)=>{
      const v=valueOf(row,axis.ch.key);
      if(!finite(v)) return;
      const yy=y(axis,v);
      if(yy>=top && yy<=bottom) {dot(xx,yy,'#1b1234',5);dot(xx,yy,axis.color,3.2);}
      html.push('<div class="'+(i?'b':'a')+'">'+esc(axis.ch.name)+' '+esc(quantity(v,axis.ch.unit,6))+'</div>');
    });
    if(row.note) html.push('<div class="note">'+esc(row.note)+'</div>');
    tip.innerHTML=html.join('');tip.hidden=false;
    tip.style.left=bounds(xx+(xx>width*.57?-tip.offsetWidth-12:12),0,width-tip.offsetWidth)+'px';
    tip.style.top=bounds(hover.y-tip.offsetHeight/2,0,height-tip.offsetHeight)+'px';
  }
  function cursorRead() {
    if(!geometry || opts.cursors.length!==2) return [];
    const {axes,s}=geometry, [a,b]=opts.cursors.map(i=>s.rows[i]);
    if(!a||!b) return [];
    const out=['A '+clock(a.t,3),'B '+clock(b.t,3),'Δt '+number((b.t-a.t)/1000,7)+tr(' s')];
    if(a.profile!==b.profile)return [...out,tr('Different settings')];
    for(const {ch} of axes) {
      const u=valueOf(a,ch.key),v=valueOf(b,ch.key);
      if(finite(u)&&finite(v)) out.push('Δ'+ch.name+' '+quantity(v-u,ch.unit,5));
    }
    return out;
  }
  function toggleCursors() {
    if(opts.cursors.length) opts.cursors=[];
    else {
      const data=geometry?.data;
      if(!data || data.length<2) return false;
      opts.cursors=[data[Math.floor((data.length-1)*.25)].row.i,data[Math.ceil((data.length-1)*.75)].row.i];
    }
    return true;
  }
  function point(e) {
    const rect=canvas.getBoundingClientRect();
    return {x:bounds(e.clientX-rect.left,geometry.l,geometry.right),y:e.clientY-rect.top};
  }
  canvas.onpointermove=e=>{
    if(!geometry) return;
    hover=point(e);
    if (drag) {
      drag.x=hover.x;
      if(anchor!=null) {
        const r=nearest(geometry.time(hover.x));
        if(r) opts.cursors[anchor]=r.i;
        document.getElementById('cursorValues').innerHTML=cursorRead().map(t=>'<span>'+esc(t)+'</span>').join('');
      }
    }
    paint();
  };
  canvas.onpointerleave=()=>{hover=null;paint();};
  canvas.onpointerdown=e=>{
    if(!geometry || e.button!==0 || !geometry.data.length) return;
    canvas.setPointerCapture(e.pointerId);
    hover=point(e);drag={start:hover.x,x:hover.x};
    anchor=null;
    if(opts.cursors.length) {
      const d=opts.cursors.map(i=>Math.abs(geometry.x(geometry.s.rows[i].t)-hover.x));
      anchor=d[0]<=d[1]?0:1;
      opts.cursors[anchor]=nearest(geometry.time(hover.x)).i;
    }
    paint();
  };
  canvas.onpointerup=e=>{
    if(!drag) return;
    const {x,start}=drag;drag=null;
    if(anchor!=null) {anchor=null;refresh();return;}
    const ts=[geometry.time(x),geometry.time(start)].sort((a,b)=>a-b);
    const a=nearest(ts[0]),b=nearest(ts[1]);
    if(!b) return;
    if(Math.abs(x-start)>7 && a.t<b.t) {
      focusAt(b.i);opts.zoom=[a.t,b.t];refresh();
    } else focusAt(b.i);
  };
  canvas.onpointercancel=()=>{drag=hover=anchor=null;paint();};
  function picture(title) {
    if(!geometry) return;
    const {width,height,axes,start,stop,r}=geometry;
    const ratio=canvas.width/width;
    const out=document.createElement('canvas'), c=out.getContext('2d');
    out.width=canvas.width;out.height=Math.ceil((height+104)*ratio);c.scale(ratio,ratio);
    c.fillStyle='#1b1234';c.fillRect(0,0,width,height+104);
    c.font='600 16px "Segoe UI",sans-serif';c.fillStyle='#f2f4fb';
    c.fillText('LCR-ST2  ·  '+title,12,23,width-24);
    c.font='13px "Segoe UI",sans-serif';c.fillStyle='#b9c3cf';
    const frequency=r.page==='SWEEP'?opts.sweepHz:r.frequency_Hz;
    c.fillText([clock(start,2)+' – '+clock(stop,2),r.page,r.mode,finite(frequency)?quantity(frequency,'Hz'):'',
      finite(r.level_V)?quantity(r.level_V,'V'):'',r.algorithm,r.zero?'ZERO':''].filter(Boolean).join('   ·   '),12,45,width-24);
    axes.forEach(({ch,color,unit,s},i)=>{
      c.fillStyle=color;
      c.fillText(ch.name+'  '+unit+'   ·   N = '+s.n,12+width*i/2,67,width/2-16);
    });
    const h=hover;hover=null;paint();c.drawImage(canvas,0,75,width,height);hover=h;paint();
    c.fillStyle='#f8ca6c';
    const ref=opts.reference;
    const refText=ref?tr('Reference ')+quantity(ref.base,axes[0].ch.unit,6)+(ref.tolerance!=null?' ±'+number(ref.tolerance)+' %':''):'';
    c.fillText([refText,...cursorRead()].join('    '),12,height+92,width-24);
    return new Promise(resolve=>out.toBlob(resolve,'image/png'));
  }
  return {render,reset,opts,choose,paint,cursorRead,toggleCursors,picture,get geometry(){return geometry;}};
})();
