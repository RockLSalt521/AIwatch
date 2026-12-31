/* Rebuild with Node.js and sharp 0.35.6: node scripts/p61_art.cjs
 * Only needed when editing artwork. The device builds the checked-in raster data.
 * All shapes, numerals and Chinese glyphs here are drawn from paths, no system fonts.
 */
const sharp = require('sharp');
const fs = require('node:fs');
const out = require('node:path').join(__dirname,'../src/ui/components/p6_art.inc');
const glyphs = {
    MONTH: 'M2 15 Q4 13 4 7 V2 H13 V15 H10 M4 6 H13 M4 10 H13',
    DAY: 'M3 2 H13 V14 H3 Z M3 8 H13',
    WEEK: 'M1 15 Q2 13 2 8 V2 H14 V15 H12 M5 5 H11 M8 4 V7 M4 7 H12 M5 10 H11 V13 H5 Z',
    MON: 'M1 8 H15',
    TUE: 'M3 4 H13 M1 12 H15',
    WED: 'M2 3 H14 M3 8 H13 M1 13 H15',
    THU: 'M1.5 3 H14.5 V13 H1.5 Z M6 3 V6 Q6 9 3.5 10.5 M10 3 V9 Q10 10 11 10 H14',
    FRI: 'M2 2 H14 M7 2 L5 14 M3 7 H12 V14 M1 14 H15',
    SAT: 'M7 1 L9 4 M1 6 H15 M6 9 L2 15 M10 9 L14 15',
    YING: 'M7 1 L8.5 3 M15 4 H2 V9 Q2 13 1 15 M4 7 L6 11 M8 6 L9.5 10 M14 6 L11 14 M4 14 H15',
    YONG: 'M1 15 Q2.5 13 2.5 9 V2 H14 V15 H11.7 M3 6 H14 M3 10 H14 M8 2 V15'
};
const numbers = [
'M32 0 Q63 0 63 35 V65 Q63 100 32 100 Q1 100 1 65 V35 Q1 0 32 0 Z M32 19 Q22 19 22 34 V66 Q22 81 32 81 Q42 81 42 66 V34 Q42 19 32 19 Z',
'M5 17 L31 1 H51 V99 H28 V26 L5 39Z',
'M1 33 Q2 0 33 0 Q63 0 63 28 Q63 45 47 59 L24 80 H63 V99 H1 V83 Q2 74 10 66 L34 42 Q43 33 42 27 Q42 18 32 18 Q22 18 22 33Z',
'M1 29 Q3 0 32 0 Q61 0 61 26 Q61 41 49 47 Q63 52 63 72 Q63 100 32 100 Q1 100 1 70 H22 Q22 82 32 82 Q42 82 42 70 Q42 57 30 57 H23 V40 H30 Q41 40 41 28 Q41 18 32 18 Q22 18 22 29Z',
'M3 57 L30 1 H56 V59 H64 V77 H56 V99 H35 V77 H0 V61 Z M18 59 H35 V22Z',
'M6 1 H60 V20 H24 L23 36 Q29 31 38 31 Q64 31 63 65 Q63 100 32 100 Q1 100 1 71 H22 Q23 82 32 82 Q42 82 42 65 Q42 49 32 49 Q25 49 22 56 H2Z',
'M62 26 L41 27 Q40 18 32 18 Q21 18 21 37 V42 Q26 36 38 36 Q63 36 63 66 Q63 100 32 100 Q1 100 1 65 V36 Q1 0 33 0 Q61 0 62 26 Z M32 53 Q22 53 22 67 Q22 82 32 82 Q42 82 42 67 Q42 53 32 53Z',
'M1 1 H63 V18 Q34 59 33 99 H10 Q11 61 40 20 H1Z',
'M32 0 Q61 0 61 27 Q61 41 50 47 Q63 53 63 71 Q63 100 32 100 Q1 100 1 71 Q1 54 14 47 Q3 41 3 27 Q3 0 32 0Z M32 17 Q23 17 23 28 Q23 40 32 40 Q41 40 41 28 Q41 17 32 17Z M32 56 Q22 56 22 69 Q22 82 32 82 Q42 82 42 69 Q42 56 32 56Z',
null
];
const colors=['#ceff37','#ff415e','#49cdfd','#a085ff','#42e4c4','#9daabd','#458dff'];
const disc=(x,y,r,c,ex='')=>'<circle cx="'+x+'" cy="'+y+'" r="'+r+'" fill="'+c+'" '+ex+'/>';
const path=(d,c,sz,ex='')=>'<path d="'+d+'" stroke="'+c+'" stroke-width="'+sz+'" stroke-linecap="round" stroke-linejoin="round" fill="none" '+ex+'/>';
const run=(c)=>disc(4,-11.5,3.1,c)+path('M-10 -2 L-6 -8 L0 -7 L6 -1 L11 -2 M1 -6 L-3 2 L4 5 L3 12 M-3 2 L-8 8 L-14 8',c,3.5);
function glyph(i,c,base){
 if(i===0)return run(c);
 if(i===1)return '<path d="M0 12 Q-15 2 -13 -6 C-12 -13 -4 -14 0 -8 C5 -14 13 -12 13 -5 Q14 2 0 12Z" fill="'+c+'"/>'+path('M-11 0 H-6 L-3 -5 L0 4 L3 -2 L5 0 H10',base,1.8);
 if(i===2&&c===colors[2])return disc(0,0,11.8,'none','stroke="'+c+'" stroke-width="2.9"')+path('M-5.5 -5 L0 0 L5.8 -5',c,2.6);
 if(i===2)return disc(0,0,12.4,c)+path('M-6 -5 L0 0 L7 -5',base,2.1)+path('M-4 8 L0 0','#f34b45',1.3)+disc(0,0,1.2,'#ff5040');
 if(i===3)return [-10,-5,0,5,10].map((x,j)=>{let h=[3.6,8.2,12,6,4.1][j];return path('M'+x+' '+(-h)+' V'+h,c,3.2)}).join('');
 if(i===4)return path('M-9 9 V3 M0 9 V-4 M9 9 V-10',c,5.4);
 if(i===5)return Array.from({length:8},(_,k)=>'<rect x="-2.5" y="-13" width="5" height="8" rx="1" transform="rotate('+45*k+')" fill="'+c+'"/>').join('')+disc(0,0,10.5,c)+disc(0,0,5,base);
 return disc(0,-9,2.6,c)+path('M-2 -2 H0 V10 M-3 10 H3',c,3.7)
}
const shapes = [];
function svg(name,w,h,body,mask=false) {
  shapes.push({ name, w, h, mask, svg:'<svg xmlns="http://www.w3.org/2000/svg" width="'+w*4+'" height="'+h*4+'" viewBox="0 0 '+w+' '+h+'">'+body+'</svg>' });
}
function symbol(i,size) {
  const bg=i===2?'#f4f6fc':colors[i], fg=[0,2,4].includes(i)?'#090b0c':'#ffffff';
  const r=size/2;
  return disc(r,r,r-.2,bg)+'<g transform="translate('+r+' '+r+') scale('+(size/43)+')">'+glyph(i,fg,bg)+'</g>';
}
['RUN','HEALTH','CLOCK','VOICE','STATS','SETTINGS','INFO'].forEach((key,i)=>{
  const d=i===0?58:46;
  svg(key,d,d,symbol(i,d));
});
svg('BACK',34,34,disc(17,17,16.8,'#252629')+path('M19 10 L12.5 17 L19 24','#fff',3.1));
svg('TITLE',44,24,'<g transform="translate(0 2) scale(1.23)">'+path(glyphs.YING,'white',1.7)+path(glyphs.YONG,'white',1.7,'transform="translate(19 0)"')+'</g>');
svg('WALK',24,24,'<g transform="translate(13 12) scale(.82)">'+run('#ceff37')+'</g>');
svg('TIMER',24,24,disc(12,13.5,8.6,'none','stroke="#35e3ff" stroke-width="2.4"')+path('M9 1.5 H15 M12 1.5 V5 M18 7 L20 5 M12 13.5 L16 9.5','#35e3ff',2.4));
svg('DOT',14,14,disc(7,7,6.7,'#132a27')+disc(7,7,5.1,'#d5ff2b'));
for(const key of ['MONTH','DAY','WEEK','MON','TUE','WED','THU','FRI','SAT']){
  svg(key,18,18,path(glyphs[key],'#fff',1.65,'transform="translate(1 1)"'));
}
numbers.forEach((d,n)=>svg('N'+n,54,70,'<g transform="translate(8 0) skewX(-6) scale(.71 .70)">'+
  '<path fill="white" fill-rule="evenodd" d="'+(d||numbers[6])+'" '+(d?'':'transform="rotate(180 32 50)"')+'/></g>',true));
svg('COLON',12,70,disc(6,22,5.7,'white')+disc(6,48,5.7,'white'));
function horizon() {
  // Shape shared with the progress marker. The horizon starts at y=204 and ends at y=148.
  const data=Buffer.alloc(240*112*2);
  for(let x=0;x<240;x++){
    const t=x/239,offset=(1-t)*(1-t)*56;
    for(let y=0;y<112;y++){
      const dy=y-22-offset,hot=Math.exp(-dy*dy/1.15);
      const glow=Math.exp(-Math.abs(dy)/6),wash=Math.max(0,Math.min(1,1-dy/52))*Math.min(1,(111-y)/22)*(dy>=0);
      const rgb=[7*wash+20*glow+175*hot,22*wash+(58+85*t)*glow+148*hot,(73+72*(1-t))*glow+42*wash+140*hot];
      let [r,g,b]=rgb.map(n=>Math.round(Math.min(n,255)));
      data.writeUInt16LE((r>>3)<<11 | (g>>2)<<5 | (b>>3),2*(240*y+x));
    }
  }
  return data;
}
async function build() {
  const text=['/* Generated by scripts/p61_art.cjs. Do not edit by hand. */'];
  function add(key,w,h,fmt,bpp,buf) {
    text.push('_Alignas(4) static const uint8_t art_'+key+'[] = {');
    for(let n=0;n<buf.length;n+=24)text.push('    '+Array.from(buf.subarray(n,n+24)).join(',')+',');
    text.push('};');
    text.push('static const lv_image_dsc_t img_'+key+' = {',
      '    .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_'+fmt+', .w = '+w+', .h = '+h+', .stride = '+w*bpp+' },',
      '    .data_size = sizeof art_'+key+', .data = art_'+key, '};');
  }
  add('HORIZON',240,112,'RGB565',2,horizon());
  for(const a of shapes) {
    const buf=await sharp(Buffer.from(a.svg)).resize(a.w,a.h).ensureAlpha().raw().toBuffer();
    if(a.mask){
      add(a.name,a.w,a.h,'A8',1,buf.filter((_,j)=>j%4===3));
    } else {
      for(let k=0;k<buf.length;k+=4)[buf[k],buf[k+2]]=[buf[k+2],buf[k]];
      add(a.name,a.w,a.h,'ARGB8888',4,buf);
    }
  }
  text.push('static const lv_image_dsc_t *const art[P6_ICON_COUNT] = {');
  for(const key of ['HORIZON',...shapes.map(s=>s.name)])text.push('    [P6_'+key+'] = &img_'+key+',');
  text.push('};','');
  fs.writeFileSync(out,text.join('\n'));
}
build().catch(err=>{console.error(err);process.exitCode=1});
