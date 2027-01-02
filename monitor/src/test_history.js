// Run with Node. Exercise the same session and time plot used by the HTML.
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const ctx=new Proxy({
  measureText:t=>({width:t.length*7}),
  createLinearGradient:()=>({addColorStop(){}})
},{get:(target,k)=>target[k]??(()=>{})});
const canvas={getContext:()=>ctx,getBoundingClientRect:()=>({width:850,height:420})};
const {Session,plot,csv,readCSV,readAI,dataOnly}=new Function('window','document','localStorage',
  ['i18n','protocol','data','plot'].map(n=>fs.readFileSync(path.join(__dirname,n+'.js'),'utf8')).join('\n')+
  '\nreturn {Session,plot,csv,readCSV,readAI,dataOnly};')({}, {getElementById:()=>canvas}, {getItem:()=>null});
function sample(s,value,extra={},cut=false){
  const n=s.rows.length;
  return s.add({page:'LCR',mode:'L',detected:'L',unit:'H',value,algorithm:'FN',flags:'',
    seq:n+1,ms:100*n,method:'VlasovLab',frequency_Hz:1000,level_V:1,status:'OK',hold:0,sleep:0,
    ...extra},cut);
}
function show(s,at=s.last){
  const r=s.rows[at.plotAt];
  return plot.render(s,r,false);
}
function check(g,values,breaks,active){
  assert.deepEqual(g.axes[0].vs,values);
  assert.deepEqual(g.data.flatMap((p,i)=>p.breakBefore?[i]:[]),breaks);
  assert.equal(g.axes[0].total,values.length);
  assert.equal(g.axes[0].s.n,active.length);
  assert.deepEqual(g.data.filter(p=>p.active).map(p=>p.row.value),active);
  assert.equal(g.axes[0].s.min,Math.min(...active));
  assert.equal(g.axes[0].s.max,Math.max(...active));
  assert.ok(Math.abs(g.axes[0].s.mean-active.reduce((a,b)=>a+b)/active.length)<1e-12);
  assert.ok(g.axes[0].low<=Math.min(...values) && g.axes[0].high>=Math.max(...values));
}
plot.opts.seconds=10;
const s=new Session('VL','usb');
const vl={frequency_Hz:100000,level_V:0.6,flags:'VL_ACTIVE|HYB',algorithm:'HYB'};
const open={status:'OPEN',algorithm:'',detected:'AUTO',unit:''};
sample(s,1);
sample(s,2);
const busy=sample(s,null,{...vl,...open,status:'BUSY'});
check(show(s),[1,2],[0],[1,2]);
sample(s,80,vl);
sample(s,90,vl);
sample(s,null,open);
check(show(s),[1,2,80,90],[0,2],[80,90]);
plot.opts.cursors=[0,3];
assert.ok(plot.cursorRead().includes('Different settings'));
plot.opts.cursors=[];
sample(s,3,{flags:'NEW'});
sample(s,4);
sample(s,null,{...vl,status:'BUSY'});
sample(s,100,vl);
check(show(s),[1,2,80,90,3,4,100],[0,2,4,6],[80,90,100]);
check(show(s,busy),[1,2],[0],[1,2]); // no later data when scrubbing
sample(s,null,{...open,ms:13000});
check(show(s),[1,2,80,90,3,4,100],[0,2,4,6],[80,90,100]);
sample(s,5,{ms:13100});
check(show(s),[5],[0],[5]);
plot.opts.seconds=0;
const all=[1,2,80,90,3,4,100,5], splits=[0,2,4,6,7], fn=[1,2,3,4,5];
for(const copy of [s,Session.load(s,structuredClone(s.rows)),readCSV(csv(s.rows,'usb'),'all'),
                   readCSV(csv(s.rows.filter(dataOnly),'usb'),'fresh')])
  check(show(copy),all,splits,fn);
assert.equal(s.rows[5].value,null);
assert.equal(s.rows.length,12);
console.log('PASS FN / VL at 100 kHz 0.6 V / FN, profiles, cursor, pause, All, CSV and saved session');

const d=new Session('D','usb');
const diode={page:'D',mode:'D',detected:'D',unit:'V',algorithm:'',reverse:0};
const add=(v,change={},cut=false)=>sample(d,v,{...diode,...change},cut);
add(1);
add(2,{IF_A:.001});
add(2,{seq:2}); // same sample, no gap
add(3);
add(4,{reverse:1});
add(5,{flags:'STALE'});
add(6);
add(7,{hold:1});
add(8);
add(9,{status:'LIMIT'});
add(10);
add(11,{},true);
add(12,{ms:1300}); // missed a 100 ms publication
add(13,{ms:1400});
add(14,{ms:1400}); // both endpoints are real
const both=show(d);
check(both,[1,2,3,4,6,8,10,11,12,13,14],[0,3,4,5,6,7,8],[1,2,3,4,6,8,10,11,12,13,14]);
assert.equal(show(d,d.rows.at(-2)).data.at(-1).row.value,13);
const prior=d.last;
add(15,{ms:1,seq:1});
assert.equal(d.last.t,prior.t); // no clock bridge in raw HID
assert.equal(show(d).data.length,12);
assert.ok(show(d).data.at(-1).breakBefore);
check(show(readCSV(csv(d.rows.filter(dataOnly),'usb'),'fresh')),[1,2,3,4,6,8,10,11,12,13,14,15],
      [0,3,4,5,6,7,8,11],[1,2,3,4,6,8,10,11,12,13,14,15]);
console.log('PASS diode, IF, polarity, repeat, STALE, HOLD, missed reports, equal timestamps and reset');

const a=new Session('Auto','usb');
const autoR={mode:'AUTO',detected:'R',unit:'ohm',algorithm:''};
sample(a,4,autoR);
sample(a,null,{...open,mode:'AUTO'});
check(show(a),[4],[0],[4]);
sample(a,999,{...autoR,detected:'C',unit:'F'});
check(show(a),[999],[0],[999]);
sample(a,8,autoR);
check(show(a),[4,8],[0,1],[4,8]);
sample(a,16,{...autoR,unit:'H'});
check(show(a),[16],[0],[16]);
sample(a,12,{...autoR,frequency_Hz:10000});
check(show(a),[4,8,12],[0,1,2],[12]);
sample(a,15,{...autoR,flags:'EST'});
check(show(a),[4,8,12,15],[0,1,2,3],[15]);
sample(a,null,{page:'HOME',status:'BUSY'});
check(show(a),[4,8,12,15],[0,1,2,3],[15]);
sample(a,9,autoR);
check(show(a),[4,8,12,15,9],[0,1,2,3,4],[4,8,9]);
console.log('PASS AUTO, mode and unit isolation, frequency, H1, temporary HOME and return');

function event(t,seq,ms,value){
  const b=Buffer.alloc(64);
  b.write('ST2B');b.writeUInt32LE(seq,4);b.writeUInt32LE(ms,8);
  b.set([3,3,3,1,4,1,1,1],16);b.writeUInt16LE(0x4020,26);b[30]=3;
  b.writeFloatLE(value,32);
  return {type:'sample',t,raw:b.toString('hex')};
}
const events=[{type:'start',format:'ST2AI/1',t:0,at:'2027-01-01T00:00:00Z'},
  event(10,31,5000,10),event(110,44,5100,20),{type:'gap',t:120},event(210,46,5200,30),
  {type:'gap',t:240},event(4500,1,21,40),event(4600,8,121,50)];
const ai=readAI(events.map(x=>JSON.stringify(x)).join('\n')+'\n','test');
for(const copy of [ai,readCSV(csv(ai.rows,'ai'),'replay')]){
  assert.deepEqual(copy.rows.map(r=>r.t),[0,100,200,4490,4590]);
  check(show(copy),[10,20,30,40,50],[0,2,3],[10,20,30,40,50]);
}
console.log('PASS synthetic AI gap, reboot, wall time and CSV');
