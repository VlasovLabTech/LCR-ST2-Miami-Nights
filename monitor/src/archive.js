/* Store bounded batches, atomically committing the new length with each batch.
   A tab closed during recording leaves the previously committed prefix readable. */
const archive=(()=>{
  let opening;
  function open() {
    if(!opening) opening=new Promise((resolve,reject)=>{
      const req=indexedDB.open('vlasovlab-st2-monitor',1);
      req.onupgradeneeded=()=>{
        req.result.createObjectStore('sessions',{keyPath:'id'});
        req.result.createObjectStore('chunks');
      };
      req.onsuccess=()=>resolve(req.result);
      req.onerror=()=>reject(req.error);
      req.onblocked=()=>reject(Error(tr('Another tab is using session storage.')));
    });
    return opening;
  }
  async function run(write,action) {
    const db=await open();
    return new Promise((resolve,reject)=>{
      const tx=db.transaction(['sessions','chunks'],write?'readwrite':'readonly');
      const req=action(tx.objectStore('sessions'),tx.objectStore('chunks'));
      tx.oncomplete=()=>resolve(req?.result);
      tx.onabort=()=>reject(tx.error || Error(tr('Recording interrupted')));
    });
  }
  const span=id=>IDBKeyRange.bound([id,0],[id,Number.MAX_SAFE_INTEGER]);
  function create(s,from,title) {
    return {id:crypto.randomUUID(),title,origin:s.origin,start:from?s.rows[from]?.time_local||new Date().toISOString():s.start,
      size:0,duration:0,complete:false,modes:[],notes:0};
  }
  async function save(s,meta,from,to,complete=false,dirty=[]) {
    const n=to-from;
    if(n<=0) return;
    const rows=s.rows;
    const copy={...meta,size:n,complete,notes:s.notes.filter(i=>i>=from && i<to).length,
      duration:rows[to-1].t-rows[from].t,
      modes:[...new Set([...meta.modes,...rows.slice(meta.size+from,to).map(currentMode)])]};
    // Re-write only the growing block and blocks containing changed notes.
    const blocks=new Set(dirty.filter(i=>i>=from&&i<to).map(i=>Math.floor((i-from)/256)));
    for(let i=Math.floor(meta.size/256);i*256<n;i++) blocks.add(i);
    await run(true,(a,b)=>{
      for(const i of blocks) b.put(rows.slice(from+256*i,Math.min(to,from+256*(i+1))),[copy.id,i]);
      a.put(copy);
    });
    Object.assign(meta,copy);
  }
  return {create,save,
    list:()=>run(false,a=>a.getAll()),
    async read(meta) {
      const blocks=await run(false,(_,b)=>b.getAll(span(meta.id)));
      const rows=blocks.flat();
      ST2.valid(rows.length===meta.size,tr('Recording size changed. Refresh the session list.'));
      return Session.load(meta,rows);
    },
    remove:id=>run(true,(a,b)=>{b.delete(span(id));a.delete(id);}),
    rename:(meta,title)=>run(true,a=>{
      const req=a.get(meta.id);
      req.onsuccess=()=>{if(req.result) a.put({...req.result,title});};
    })
  };
})();
