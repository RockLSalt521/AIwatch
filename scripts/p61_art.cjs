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
function svg(name,w,h,body,mask=false,target=shapes) {
  target.push({ name, w, h, mask, svg:'<svg xmlns="http://www.w3.org/2000/svg" width="'+w*4+'" height="'+h*4+'" viewBox="0 0 '+w+' '+h+'">'+body+'</svg>' });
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

// Pressed labels share TITLE's 16-unit grid and baseline. Narrow the strokes
// of dense characters to keep counters open at the final 44 × 24 resolution.
const speech = 'M1.8 1.5 L4.2 3.5 M1 6.3 H3.65 V14.3 L6.15 12.2 ';
const move = 'M1.55 1.65 L3.6 3.7 M1 6.55 H3.6 V12.25 L1 14.6 M3.6 12.25 Q5.8 14.6 9 14.6 H15 ';
const person = 'M4.65 1 L1 7 M3.1 4 V15 ';
const menuGlyphs = {
  '运': [move + 'M6.5 2.2 H13.7 M5.45 5.9 H14.85 M9.15 5.9 Q7.9 9.15 5.8 11.55 L13.7 10.8 M12.05 8.3 L14.5 12.1', 1.52],
  '动': ['M1.65 2.5 H6.85 M1 6.4 H7.45 M4.05 6.4 L1.3 13 L6.45 12 M5.5 9.8 L6.95 13.25 M8.2 4.85 H14.85 L14.05 13.45 Q13.9 15.25 11.55 14.5 M10.85 1 Q10.9 10.75 7.45 14.95', 1.55],
  '时': ['M1.3 2.55 H5.6 V12.75 H1.3 Z M1.3 7.65 H5.6 M7.1 5.1 H15 M12.45 1 V13.8 Q12.45 15.4 9.55 14.75 M7.95 7.8 L9.55 10.3', 1.64],
  '钟': ['M3.55 1 L1 5.85 M2.8 2.95 H6.1 M1.95 6.3 H6.05 M1 9.8 H6.45 M3.95 6.3 V14.95 L6.55 13.15 M8.05 4.05 H14.95 V10.35 H8.05 Z M11.5 1 V15', 1.54],
  '健': ['M3.9 1 L1 7 M2.85 3.7 V15 M4.55 2.9 H7.35 L5.05 7.55 H7.3 Q7 12.3 4.45 15 M4.5 9.5 Q6 14.6 10.95 14.6 H15 M9 2.5 H14 V6.95 H9 M7.95 4.7 H15 M8.75 9.25 H14.45 M8.05 11.65 H15 M11.35 1 V13.1', 1.32],
  '康': ['M8 1 L9 2.6 M15 2.6 H2.95 V8.5 Q2.95 13 1 15 M5.5 4.95 H13.5 V9.15 H5.5 M4.2 7.05 H15 M8.85 2.65 V14.1 Q8.85 15.25 6.85 14.85 M4.65 10.5 L6.3 11.5 M3.85 14.5 L8.65 12 M9.15 9.45 Q10.85 12.6 15 14.35 M14.5 10.3 L12 11.95', 1.34],
  '语': [speech + 'M6.5 1.75 H14.65 M9.95 1.75 L8.45 8.05 M6.85 4.85 H13.2 V8.05 M5.75 8.05 H15 M7.15 10.5 H14 V14.8 H7.15 Z', 1.5],
  '音': ['M7.3 1 L8.55 2.8 M2.25 2.8 H13.75 M4.85 3.35 L6 6.25 M11.5 3.35 L10.1 6.25 M1 6.25 H15 M3.2 8.7 H12.8 V14.9 H3.2 Z M3.2 11.8 H12.8', 1.48],
  '设': [speech + 'M5.9 6.25 Q8 5 8 3.1 V1.7 H12.6 V4.95 Q12.6 5.9 13.45 5.9 H15 M6.55 8.1 H14 Q12.15 12.95 5.8 14.95 M7.9 8.1 Q9.35 12.65 15 14.95', 1.52],
  '置': ['M2.15 1.2 H13.85 V3.8 H2.15 Z M6.05 1.2 V3.8 M9.95 1.2 V3.8 M1 5.85 H15 M8 3.85 V7.9 M3.85 14.95 V7.9 H12.15 V14.95 M3.85 10.25 H12.15 M3.85 12.6 H12.15 M1 14.95 H15', 1.3],
  '信': [person + 'M9.15 1 L10.45 3 M5.65 3.25 H15 M6.75 5.8 H14 M6.75 8.35 H14 M6.9 10.9 H13.85 V14.85 H6.9 Z', 1.5],
  '息': ['M7.55 1 L6.4 2.55 M3.6 2.55 H12.4 V9.55 H3.6 Z M3.6 4.85 H12.4 M3.6 7.2 H12.4 M2.8 11.6 L1 14.5 M5.2 11.65 V13.8 Q5.2 14.95 6.45 14.95 H10.15 Q11.55 14.95 11.55 13 M7.5 10.9 L9.3 12.5 M12.9 11.4 L15 14.1', 1.4],
  '统': ['M4.2 1 L1.15 6.5 L4.75 6 M5.95 4 L1.45 11.05 L5.7 10.05 M1 14.75 L5.7 13.1 M9.7 1 L10.9 3.25 M6.5 3.25 H15 M9.9 3.25 L6.55 7.8 L13.7 7.1 M12.15 5.15 L14.8 8.3 M8.65 7.65 Q8.8 13.4 5.75 15 M11.65 7.5 V13.9 Q11.65 14.85 12.65 14.85 H13.85 Q14.95 14.85 14.95 12.55', 1.42],
  '计': [speech + 'M6.05 6.6 H15 M10.5 1 V15', 1.67],
  '返': [move + 'M14.05 1.15 Q10.95 2.15 6.85 2.35 V6.15 Q6.85 9.95 5.15 11.95 M6.85 5.45 H14.15 Q12.45 10.35 7.6 12.15 M8.45 5.7 Q9.8 9.95 14.95 12.1', 1.45],
  '回': ['M1.45 1.55 H14.55 V14.6 H1.45 Z M5.25 5.35 H10.75 V10.8 H5.25 Z', 1.67]
};
const labels = {
  RUN:'运动', CLOCK:'时钟', HEALTH:'健康', VOICE:'语音',
  SETTINGS:'设置', INFO:'信息', STATS:'统计', BACK:'返回'
};
for(const [key, label] of Object.entries(labels)){
  const lines = [...label].map((ch, i) => {
    const [d, stroke] = menuGlyphs[ch];
    return path(d, 'white', stroke, 'transform="translate('+19*i+' 0)"');
  }).join('');
  svg('NAME_'+key, 44, 24, '<g transform="translate(0 2) scale(1.23)">'+lines+'</g>');
}

// The switch shows the *next* layout. Match the 34 px back button and
// place the prototype's 24-unit glyph in a 20 px box.
function mode(name, body) {
  svg('MODE_'+name,34,34,disc(17,17,16.8,'#252629')+
    '<g transform="translate(7 7) scale('+(20/24)+')">'+body+'</g>');
}
const ring = [[12,3.3],[19.5,7.7],[19.5,16.3],[12,20.7],[4.5,16.3],[4.5,7.7]];
const honey = [[8,5],[16,5],[4,12],[12,12],[20,12],[8,19],[16,19]];
mode('RING',disc(12,12,3.75,'#fff')+ring.map(([x,y])=>disc(x,y,1.82,'#fff')).join(''));
mode('HONEY',honey.map(([x,y])=>disc(x,y,2.8,'#fff')).join(''));
mode('LIST',path('M9 5h12M9 12h12M9 19h12M3.5 5h.2M3.5 12h.2M3.5 19h.2','#fff',2.15));
svg('CHEVRON',12,16,path('M3 2 L9 8 L3 14','#878b95',2.15));

// Only menu previews need these eight sample apps. The device reuses the
// same 46 px artwork for every occurrence of an icon in the long lists.
const demoShapes = [];
const ink = '#090b0c';
const solid = (d,c='#fff')=>'<path fill="'+c+'" fill-rule="evenodd" d="'+d+'"/>';
function demo(id,base,body) {
  svg('DEMO_'+id,46,46,'<g transform="scale('+(46/60)+')">'+
    disc(30,30,29.5,base)+body+'</g>',false,demoShapes);
}
demo(0,'#288dff', // 天气
  disc(37,23,8.8,'#ffda36')+
  solid('M19 43a7.5 7.5 0 0 1-1-14.9A10.5 10.5 0 0 1 38.6 30 6.6 6.6 0 1 1 41 43Z'));
demo(1,'#ff3159', // 音乐
  solid('M23 21q0-2 2-2.5l16-3.8q2-.5 2 1.5V38c0 6-12 8.6-12 2 0-3.2 3.3-5.6 8.4-5.9V23L26.6 26v14c0 6.8-12.6 9.1-12.6 2.1 0-3.6 4-5.8 9-6Z'));
demo(2,'#ff6b26', // 日历
  solid('M18 18H42Q46 18 46 22V41Q46 45 42 45H18Q14 45 14 41V22Q14 18 18 18')+
  path('M22 15V22M38 15V22',ink,3.6)+path('M16 26H44','#ff6b26',2.5)+
  [21,30,39].map(x=>disc(x,32,2.2,ink)+disc(x,39,2.2,x===30?'#ff4a35':ink)).join(''));
demo(3,'#4ad9f5', // 指南针
  path('M30 14a16 16 0 1 1 0 32 16 16 0 1 1 0-32',ink,3)+
  solid('M38.5 18.5 35 33 25 27Z','#fa304c')+solid('M21.5 41.5 25 27 35 33Z',ink)+
  disc(30,30,2.4,'#fff'));
demo(4,'#ffbd1e', // 计算器
  path('M15 21H27M21 15V27M34 21H46M16.5 34.5L25.5 43.5M25.5 34.5L16.5 43.5M34 36H46M34 43H46',ink,3.9));
demo(5,'#ff405b', // 录音
  path('M19 29a11 11 0 0 0 22 0M30 40V46M24 46H36','#fff',3.3)+
  solid('M23.8 19a6.2 6.2 0 1 1 12.4 0v10a6.2 6.2 0 1 1-12.4 0Z'));
demo(6,'#8055ff', // 助手
  solid('M27 14C29 26 31 28 43 30 31 32 29 34 27 46 25 34 23 32 11 30 23 28 25 26 27 14Z')+
  solid('M41 11Q42.5 18 49 19Q42.5 20 41 27Q39 20 33 19Q39 18 41 11Z','#89fbff')+
  disc(40,42,2.8,'#89fbff'));
demo(7,'#fcd034', // 提醒
  solid('M30 13a3 3 0 0 1 3 3v1c8 2 8 9 8.5 15q.4 3 3.4 5.5Q47 41 43 41H17q-4 0-1.9-3.5 3-2.5 3.4-5.5C19 26 19 19 27 17v-1a3 3 0 0 1 3-3M25 43a5.2 5.2 0 0 0 10 0Z',ink));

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
  async function writeImage(a) {
    const buf=await sharp(Buffer.from(a.svg)).resize(a.w,a.h).ensureAlpha().raw().toBuffer();
    if(a.mask){
      add(a.name,a.w,a.h,'A8',1,buf.filter((_,j)=>j%4===3));
    } else {
      for(let k=0;k<buf.length;k+=4)[buf[k],buf[k+2]]=[buf[k+2],buf[k]];
      add(a.name,a.w,a.h,'ARGB8888',4,buf);
    }
  }
  for(const a of shapes) await writeImage(a);
  text.push('#ifdef AIWATCH_MENU_PREVIEW');
  for(const a of demoShapes) await writeImage(a);
  text.push('#endif');
  text.push('static const lv_image_dsc_t *const art[P6_ICON_COUNT] = {');
  for(const key of ['HORIZON',...shapes.map(s=>s.name)])text.push('    [P6_'+key+'] = &img_'+key+',');
  text.push('#ifdef AIWATCH_MENU_PREVIEW');
  for(const {name} of demoShapes)text.push('    [P6_'+name+'] = &img_'+name+',');
  text.push('#endif','};','');
  fs.writeFileSync(out,text.join('\n'));
}
build().catch(err=>{console.error(err);process.exitCode=1});
