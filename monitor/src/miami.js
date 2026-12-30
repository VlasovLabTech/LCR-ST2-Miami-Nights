/* Keep the same glyph masks, colour bands and four-row shadow as mn_raster.h.
   The selectable localized number remains in the output for screen readers. */
const writeDigits=(()=>{
  const masks=atob(sprites.rows), idx=atob(sprites.index);
  const tiles=new Map(), height=80;
  const color=i=>{
    const v=sprites.palette[i];
    return 'rgb('+[(v>>11)*255/31,((v>>5)&63)*255/63,(v&31)*255/31].join(',')+')';
  };
  for (const key of '0123456789,−') {
    const tile=document.createElement('canvas');
    const w=key===','?12:key==='−'?30:48;
    tile.width=w;tile.height=height;
    const c=tile.getContext('2d');
    for(let y=0;y<76;y++) {
      const row=6*idx.charCodeAt(76*Number(key)+y);
      const ink=color(key===','?7:y<26?10:y<40?9:y<54?8:y<66?7:6);
      for(let x=0;x<w;x++) {
        const bit=key===','?y>=64:key==='−'?y>=32&&y<44:masks.charCodeAt(row+(x>>3))&(128>>(x%8));
        if(!bit) continue;
        c.fillStyle=color(3);c.fillRect(x,y+4,1,1);
        c.fillStyle=ink;c.fillRect(x,y,1,1);
      }
    }
    tiles.set(key,tile);
  }
  const canvas=$('digits');
  let last;
  return (value,unit='')=>{
    txt('units',unit);
    if(value===last) return;
    last=value;
    txt('digitsLabel',value);
    value=value.replace('.',',');
    const valid=/^−?\d+(,\d+)?$/.test(value) && value.length<=9;
    $('reading').classList.toggle('overdrive',valid);
    canvas.hidden=!valid;
    if(!valid) return;
    const glyphs=Array.from(value,k=>tiles.get(k));
    canvas.width=glyphs.reduce((width,t)=>width+t.width+(t.width===12?12:6),-6);
    canvas.height=height;
    const c=canvas.getContext('2d');
    let x=0;
    for(const tile of glyphs) {
      c.drawImage(tile,x,0);
      x+=tile.width+(tile.width===12?12:6);
    }
  };
})();

const miami=(()=>{
  let compact=false,tab='monitor';
  try { compact=localStorage.getItem('st2.compact')==='1'; } catch {}
  function update(name=tab) {
    tab=name;
    document.body.classList.toggle('compact',compact);
    for(const id of ['compact','scopeCompact']){
      const button=$(id);
      button.setAttribute('aria-pressed',String(compact));
      button.title=compact?tr('Show panorama'):tr('Hide panorama');
      button.setAttribute('aria-label',button.title);
    }
    show('controls',tab==='monitor');
  }
  $('compact').onclick=$('scopeCompact').onclick=()=>{
    compact=!compact;
    update();
    try { localStorage.setItem('st2.compact',compact?'1':'0'); } catch {}
  };
  return {update};
})();
