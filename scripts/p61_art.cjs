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

// Motion captions are small A8 masks. Reuse the menu grid; only the
// watch chooses the tint. The device does not need a CJK font or Node.js.
const water = 'M1.6 1.4 L4.3 3.3 M1 5.5 L3.8 7.2 M1.3 14.6 L4.2 9.7 ';
const tree = 'M1 4.8 H6 M3.6 1 V15 M3.5 4.9 Q2.6 9 1 11 M3.8 6.4 L5.8 8.6 ';
const blue = 'M6.1 2.4 H14.4 M6.6 4.4 H14 M5.4 6.5 H15 M10.3 1 V6.5 M7 15 V8.4 H13.7 V14 Q13.7 15.3 11.6 14.9 M7 10.5 H13.7 M7 12.5 H13.7 ';
const hand = 'M1 4.7 H5.5 M3.45 1 V14 Q3.45 15.2 1.5 14.8 M1 10 L5.6 8.1 ';
const motionGlyphs = {
  ...menuGlyphs,
  '今': ['M1 7 Q5.6 4.7 8 1 Q10.2 4.5 15 6.8 M7 5.4 L9 7.5 M2.7 9.2 H13 L8.7 15', 1.65],
  '日': [glyphs.DAY, 1.75],
  '步': ['M1 6.6 H15 M4 2.5 V6.6 M8 1 V6.6 M8 3.4 H13.6 M8 6.6 V10.5 L6.6 10.3 M5 8.5 L1.5 11.4 M11.8 8.2 L14.8 10.6 M12.8 9.4 Q9.5 14.6 2.3 15', 1.5],
  '数': ['M1 4.3 H7.7 M4.3 1 V7.4 M1.6 1.5 L2.6 3 M7 1.4 L6 3 M4 4.4 L1 7.2 M4.5 4.4 L7.1 6.3 M1 9.2 H7.8 M4 7.3 L2.1 11.5 L7 14 M6.6 9.2 Q6.2 13.4 1 15 M10.5 1 Q9.8 5 7.9 7.8 M9.8 4.2 H15 M13.7 4.2 Q13.2 12 7.9 15 M9.5 5 Q10.6 12.6 15 15', 1.32],
  '目': ['M2.8 1.6 H13.2 V14.5 H2.8 Z M2.8 5.8 H13.2 M2.8 10.1 H13.2', 1.68],
  '标': [tree + 'M7.4 2.5 H14.3 M6.4 6.5 H15 M10.8 6.5 V14 Q10.8 15.3 8.8 14.8 M8 8.8 L5.8 13.1 M13 8.8 L15 13.1', 1.53],
  '活': [water + 'M14 1.4 Q11.7 2.5 6 2.7 M5.2 6.1 H15 M10.2 2.5 V9.4 M6.5 9.4 H14 V14.6 H6.5 Z', 1.6],
  '分': ['M5.8 1.4 Q4.2 5 1 7.4 M10.2 1.4 Q11.7 5 15 7.2 M3.2 7.1 H12.5 L11.9 13.5 Q11.8 15.5 9 14.7 M6.8 7.1 Q6.5 12.6 1.9 15', 1.71],
  '本': ['M1.5 4.6 H14.5 M8 1 V15 M7.6 4.8 Q5.7 9.8 1 12.8 M8.5 4.8 Q10.5 9.7 15 12.8 M5 11.6 H11', 1.68],
  '次': ['M1.5 2.6 L4.3 5 M1.1 13.8 L4.5 8.8 M8.3 1 Q7.4 4.9 5.4 7.1 M7.5 3.8 H15 L13.5 7.1 M10.2 6 Q10 12.5 4.7 15 M10 8 Q11 12.6 15 15', 1.64],
  '详': [speech + 'M7.3 1.1 L8.6 3.5 M13.3 1.1 L12 3.5 M6.2 3.6 H14.8 M7 7 H14 M5.8 10.5 H15 M10.5 3.6 V15', 1.5],
  '情': ['M1.5 4.7 L1 8.2 M3.3 1 V15 M4.5 4.1 L5.3 5.5 ' + blue, 1.33],
  '清': [water + blue, 1.33],
  '零': ['M2.5 1 H13.5 M1.3 5.7 V3 H14.7 V5.7 M8 1 V7 M3.3 4.9 H5.9 M3.3 6.8 H5.9 M10.1 4.9 H12.7 M10.1 6.8 H12.7 M1 10.9 Q5.6 9.9 8 7.6 Q10.4 9.9 15 10.9 M7.4 9.5 L8.5 10.5 M4 11.8 H12 L8.8 14.1 M6.1 13.4 L10.4 15', 1.17],
  '确': ['M1 2.3 H5.7 M3.7 2.3 Q3 6 1 9 M1.9 7.2 H5.2 V13.2 H1.9 Z M9.1 1 L6 5 M8.2 2.2 H12.4 L10.7 5 M5.7 15 Q7.1 12.3 7.1 9.5 V5 H14.6 V14 Q14.6 15.2 12.9 14.8 M7.2 8.1 H14.6 M7.1 11.1 H14.6 M10.8 5 V14.2', 1.3],
  '认': [speech + 'M10.1 1.3 Q10.2 11 5.5 15 M10.1 3.5 Q10.9 11.3 15 15', 1.7],
  '中': ['M1.8 4 H14.2 V11 H1.8 Z M8 1 V15', 1.69],
  '静': ['M1.4 2.4 H7.1 M1.9 4.4 H6.7 M1 6.4 H7.6 M4.3 1 V6.4 M1.9 15 V8.3 H6.6 V14 Q6.6 15 5.3 14.9 M2 10.4 H6.6 M2 12.5 H6.6 M10.6 1 L7.9 4.8 M9.8 2.2 H13.7 L11 5 M8.1 5 H14 V11.1 H8.2 M7.9 8 H15 M11 5 V14 Q11 15.3 9 14.8', 1.25],
  '止': ['M1 14 H15 M4 4.2 V14 M8.5 1 V14 M8.5 6 H14', 1.75],
  '抬': [hand + 'M10 1 L6.3 6.8 L13.7 6 M12.1 3.3 L15 7.2 M7.2 9.1 H13.9 V14.6 H7.2 Z', 1.53],
  '腕': ['M1 15 Q1.7 12 1.7 7 V1.8 H4.9 V14 Q4.9 15.1 3.5 14.9 M1.7 6 H4.9 M1.7 10 H4.9 M9.5 1 L10.6 2.7 M6.3 4.8 V2.8 H14.7 V4.8 M8.1 5.1 Q7.3 8.5 5.8 10 M7.7 7 H9.8 Q9.1 12.6 6 15 M6.8 8.9 L8.7 10.8 M12.8 10.7 Q14.2 11 14.2 10 V6.1 H11.2 V13.5 Q11.2 14.7 12.2 14.7 H14 Q15 14.7 15 12.9', 1.24],
  '等': ['M3.6 1 L1 4.6 M2.8 2.5 H7 M4.6 2.6 L5.5 4.3 M10 1 L8 4.1 M9.3 2.5 H15 M12 2.5 L13.1 4.2 M2.6 5.7 H13.4 M8 4.4 V8 M1 8 H15 M1.7 10.6 H14.3 M11 8 V14 Q11 15.4 8.5 14.7 M4 11.9 L5.8 13.8', 1.32],
  '待': ['M4.7 1 L1.2 4.6 M5 5 L1 9.6 M3.4 7.3 V15 M6.9 3.4 H14.1 M10.5 1 V6.5 M5.8 6.5 H15 M5.9 9.5 H15 M12.3 6.5 V14 Q12.3 15.4 10 14.8 M7 11 L8.5 13.1', 1.49],
  '采': ['M13.6 1.2 Q9.2 2.1 2.1 2.4 M3 4 L4.5 6.5 M7.2 3.7 L8.4 6 M12.9 3.3 L11.2 6.3 M1.1 8.6 H14.9 M8 7 V15 M7.3 8.8 Q5 12 1 14 M8.7 8.8 Q11 12 15 14', 1.47],
  '样': [tree + 'M7.5 1 L8.8 3.6 M13.4 1 L12.1 3.6 M6.6 3.7 H14.8 M7.2 7 H14 M6.4 10.5 H15 M10.7 3.7 V15', 1.5],
  '传': [person + 'M6.3 3.7 H14 M5.2 6.6 H15 M10.1 1 L7.4 9.5 H14 L10.7 13.6 M7.4 12.1 L13 15', 1.56],
  '感': ['M1 10 Q2.8 7.7 2.8 4 V2.8 H14.5 M4.5 5 H9 M4.9 7 H8.8 V9.5 H4.9 Z M10.5 1 Q10.6 6.8 13.6 9.7 Q14.7 10.6 15 8 M12.3 1 L13.5 2.4 M14 4.6 Q12.8 7.9 9.7 10.1 M2.6 11.6 L1 14.3 M5 11.6 V13.7 Q5 14.9 6.1 14.9 H10 Q11.5 14.9 11.6 13.1 M7.4 11 L9.1 12.6 M13 11.4 L15 14', 1.26],
  '器': ['M2 1.4 H6.4 V4.8 H2 Z M9.6 1.4 H14 V4.8 H9.6 Z M1 7 H15 M8 5.3 Q7.5 9.3 1 10.5 M8 7 Q10.1 9.6 15 10.5 M11 5.5 L12 6.8 M2 11.2 H6.4 V14.8 H2 Z M9.6 11.2 H14 V14.8 H9.6 Z', 1.28],
  '离': ['M7.3 1 L8.5 2.4 M1 2.5 H15 M3.6 3.9 V7.7 H12.4 V3.9 M6.1 4 L9.9 6.6 M9.9 4 L6.1 6.6 M2.1 15 V9.6 H13.9 V14 Q13.9 15.3 11.9 14.8 M7.8 7.8 L5.1 12.9 L10.3 12.4 M9.6 11.3 L11 13.7', 1.25],
  '线': ['M4.2 1 L1.1 6.1 L4.7 5.7 M5.9 4 L1.5 10.7 L5.7 9.8 M1 14.3 L5.5 12.9 M6.4 5 L14.6 3.5 M6 8.5 L15 6.9 M9.2 1 Q9.4 11.4 13.2 14.5 Q14.7 15.6 15 12.1 M11.9 1 L13.4 2.2 M13.5 9 Q11.1 12.6 6.6 14.8', 1.44],
  '校': [tree + 'M9.6 1 L10.8 3.1 M6.6 3.2 H15 M9 4.9 L6.5 8 M12.2 4.9 L14.9 8.1 M8.1 7.9 Q10.2 12.8 15 15 M13.2 7.9 Q11.1 12.9 6.2 15', 1.46],
  '存': ['M1.4 3.7 H14.8 M7.2 1 Q5 7.5 1 10.5 M3.8 7.5 V15 M7.1 6.3 H14 L10.3 9 V14 Q10.3 15.4 7.8 14.8 M5.4 10.1 H15', 1.52],
  '储': ['M3.7 1 L1 7 M2.8 4 V15 M5.1 1.5 L6.7 3.6 M4.3 6 H5.9 V13.5 L7.4 12 M8 3.5 H12.4 M10.6 1 V6.6 M7.4 6.6 H15 M14.7 2 Q12.1 7 7 9.7 M8.8 9 H14.3 V14.8 H8.8 Z M8.8 11.9 H14.3', 1.27]
};
const motionCaptions = {
  TODAY: ['今日步数', 64, 18], GOAL: ['目标', 30, 16], STEPS: ['步', 16, 16],
  ACTIVE: ['活动', 30, 16], MIN: ['分', 16, 16], SESSION: ['本次', 30, 16],
  DETAILS: ['运动详情', 72, 20], RESET: ['本次清零', 72, 20], CONFIRM: ['确认清零', 72, 20],
  MOVING: ['运动中', 48, 18], STILL: ['静止', 32, 18], WAKES: ['抬腕', 30, 16],
  WAIT: ['等待采样', 64, 18], ERROR: ['传感器离线', 80, 18],
  TIME: ['等待校时', 64, 18], STORAGE: ['存储离线', 64, 18]
};
function captionSet(prefix, captions, letters) {
  for (const [key, [label, w, h]] of Object.entries(captions)) {
    const scale = Math.min((h - 2) / 17, w / label.length / 16);
    const lines = [...label].map((ch, i) => {
      const [d, stroke] = letters[ch];
      const x = w * (i + 0.5) / label.length;
      return path(d, 'white', stroke,
        'transform="translate('+x+' '+h/2+') scale('+scale+') translate(-8 -8)"');
    }).join('');
    svg(prefix+key, w, h, lines, true);
  }
}
captionSet('M_', motionCaptions, motionGlyphs);

// Keep the 40-unit Health design grid and share the 16-unit stroke alphabet.
svg('H_HEART',36,36,'<g transform="scale(.9)">'+
  '<path d="M20 35C-12 15 11-2 20 11 29-2 52 15 20 35Z" fill="#ff4964"/>'+
  path('M6 19h8l3-6 5 12 3-6h9','#191216',2.6)+'</g>');
svg('H_DROP',36,36,'<g transform="scale(.9)">'+
  '<path d="M20 3C15 11 7 18 7 24a13 13 0 0 0 26 0C33 18 25 11 20 3Z" fill="#54cbff"/>'+
  path('M13 23q0 6 6 7','#e0f9ff',3)+'</g>');
const healthGlyphs = {
  ...motionGlyphs,
  '加': ['M1 4.8 H7.4 L6.7 13.5 Q6.6 15.2 4.2 14.7 M3.9 1 Q4.1 10.4 1 14.8 M9.6 3.7 H14.8 V13.5 H9.6 Z', 1.6],
  '载': ['M2.4 2.6 H8 M5.1 1 V5.1 M1 5.1 H15 M1.4 7.7 H8.6 M4.3 5.8 L2 10.6 H8.3 M5.9 9 V15 M1 13.4 L8.8 12.3 M10.1 1 Q10.1 11.2 13.8 14.5 Q14.8 15.4 15 12 M12.1 1.5 L14 3.4 M13.9 7 Q12.8 11 8.6 15', 1.3],
  '重': ['M13.3 1 Q9.2 1.9 2.6 2 M1 4 H15 M3.1 6 H12.9 V10.6 H3.1 Z M3.1 8.3 H12.9 M8 1.7 V14.9 M2.5 12.7 H13.5 M1 14.9 H15', 1.28],
  '试': [speech + 'M6.3 4.5 H15 M6.4 8 H10.1 M8.2 8 V13.4 M5.8 14.2 L10.7 12.8 M11.4 1 Q11.4 12.7 14.1 14.7 Q14.8 15.3 15 11.9 M13.2 1.6 L14.5 3', 1.42],
  '值': [person + 'M5.7 2.9 H15 M9.9 1 V5.1 M7 14.5 V5.1 H13.6 V14.5 M7 7.4 H13.6 M7 9.8 H13.6 M7 12.1 H13.6 M5.1 14.5 H15', 1.28],
  '心': ['M2.9 6.2 L1 12.2 M5.5 5.2 V12.6 Q5.5 14.6 7.1 14.6 H10 Q11.9 14.6 12 11.3 M6.9 1.5 L10 4.6 M12.7 5.9 L15 11.5', 1.76],
  '率': ['M7.1 1 L8.4 2.7 M1.6 2.8 H14.4 M7.9 2.8 L5.6 6 L9.1 5.8 M10.1 4.4 L5.9 9 L10.3 8.6 M9.6 7.3 L11 9.6 M1.9 4.6 L4.1 6.1 M1.4 9.4 L4.3 7.6 M14 4.5 L11.9 6.2 M12 7.6 L14.6 9.3 M1 11.6 H15 M8 9.6 V15', 1.31],
  '估': [person + 'M5.8 5.2 H15 M10.4 1 V9.1 M6.8 9.1 H14 V14.6 H6.8 Z', 1.65],
  '算': ['M3.4 1 L1 4 M2.8 2 H7.3 M4.6 2 L5.5 3.5 M9.8 1 L8.1 3.4 M9.1 2 H15 M11.9 2 L12.7 3.5 M3.6 4.4 H12.5 V10 H3.6 Z M3.6 6.3 H12.5 M3.6 8.1 H12.5 M1 12.1 H15 M5.6 10 Q5.9 13.7 2.1 15 M10.7 10 V15', 1.2],
  '血': ['M7.4 1 L5.9 4 M2.7 13.9 V4 H13.3 V13.9 M6.2 4 V13.9 M9.8 4 V13.9 M1 13.9 H15', 1.59],
  '氧': ['M4.6 1 Q3.3 3.7 1 5.5 M3.8 2.2 H14.5 M4.2 4.3 H13.2 M2.6 6.4 H12.7 Q12.7 12.6 14 14.5 Q14.8 15.6 15 12.3 M4.7 6.8 L5.5 8.7 M9 6.8 L8.2 8.7 M2.1 8.8 H11.3 M2.8 10.9 H10.5 M1 13 H11.7 M6.7 8.8 V15', 1.24],
  '/': ['M11 1 L5 15', 1.72],
  '查': ['M1.6 3.2 H14.4 M8 1 V7 M7.2 3.2 Q5.1 5.9 1 7.5 M8.8 3.2 Q11.2 6 15 7.5 M3.8 7.6 H12.2 V12.4 H3.8 Z M3.8 10 H12.2 M1.5 14.8 H14.5', 1.34],
  '看': ['M13.2 1 Q9 1.8 2.5 1.9 M2.2 4 H13.5 M1 6.2 H15 M7.7 1.8 Q6.6 8.5 1 11.9 M5 8.2 H13.1 V14.7 H5 Z M5 10.3 H13.1 M5 12.5 H13.1', 1.27],
  '记': [speech + 'M6.6 2.4 H13.6 V7.6 H7.1 V13.1 Q7.1 14.7 8.8 14.7 H13.2 Q15 14.7 15 11.9', 1.66],
  '录': ['M3.6 1.5 H12.7 V6.8 M3.8 4.1 H12.7 M1 6.8 H15 M8 6.8 V13.8 Q8 15.2 5.6 14.8 M2.4 8.4 L4.7 10.1 M1.3 13.8 L7.9 10.5 M8.3 8 Q10.3 12.1 15 13.9 M13.7 8.4 L10.6 10.6', 1.43],
  '启': ['M7.4 1 L8.6 2.9 M1.2 14.9 Q3.4 12.5 3.4 7.2 V3 H13.8 V7.2 H3.4 M5.6 10 H13.8 V14.7 H5.6 Z', 1.57],
  '请': [speech + blue, 1.33],
  '放': ['M3.5 1 L4.7 3.5 M1 3.8 H7.8 M3.4 4 Q3.7 11.1 1 14.5 M3.4 7.1 H6.7 L6 13.5 Q5.9 15.2 3.7 14.7 M10.6 1 Q9.6 5.1 7.7 7.8 M9.7 4.1 H15 M13.6 4.1 Q13.1 11.2 7.6 15 M9.4 5.2 Q10.6 12 15 14.9', 1.42],
  '上': ['M7.2 1.2 V14.1 M7.2 6.5 H13.6 M1 14.1 H15', 1.78],
  '手': ['M13.4 1 Q9.7 2.3 2.2 2.6 M8.3 2.1 V13.5 Q8.3 15.4 5.1 14.7 M2.3 6.1 H13.7 M1 10 H15', 1.6],
  '指': [hand + 'M7.3 1 V5.4 Q7.3 6.4 8.8 6.4 H13.5 Q14.9 6.4 15 4.3 M14.1 1.7 L7.3 3.7 M7.5 8.6 H14.2 V14.8 H7.5 Z M7.5 11.7 H14.2', 1.42],
  '测': [water + 'M5.6 10.6 V2 H10.2 V10.6 M7.9 4.5 V8.3 Q7.9 13.3 4.8 15 M8.3 11.5 L10.8 14.6 M12.3 3.4 V11.3 M14.9 1 V14 Q14.9 15.3 12.6 14.8', 1.33],
  '量': ['M3.4 1.1 H12.6 V5 H3.4 Z M3.4 3 H12.6 M1 6.8 H15 M3.2 8.5 H12.8 V11.9 H3.2 Z M3.2 10.2 H12.8 M8 8.5 V14.9 M2.6 13.4 H13.4 M1 15 H15', 1.1],
  '保': [person + 'M6.8 1.7 H13.8 V6 H6.8 Z M5.3 8.8 H15 M10.3 6 V15 M9.6 8.8 Q8 12.1 5.2 14 M11.1 8.8 Q12.6 12 15 14', 1.48],
  '持': [hand + 'M7.1 3.4 H14 M10.5 1 V6.4 M6 6.4 H15 M6.2 9.4 H15 M12.4 6.4 V14 Q12.4 15.3 10 14.9 M7.2 11 L8.6 13', 1.43],
  '已': ['M2 1.9 H13 V7.6 H2.9 M2.9 5.3 V12.8 Q2.9 14.6 4.8 14.6 H12.7 Q14.8 14.6 14.8 11.5', 1.73],
  '得': ['M4.8 1 L1.2 4.6 M5 5 L1 9.6 M3.4 7.3 V15 M7 1.4 H13.7 V6.1 H7 Z M7 3.7 H13.7 M6.1 8.2 H14.5 M5.6 10.4 H15 M12.2 8.2 V14 Q12.2 15.3 10.1 14.8 M7.1 11.9 L8.4 13.5', 1.36],
  '号': ['M3.6 1.4 H12.4 V5.5 H3.6 Z M1 8.1 H15 M5.6 8.1 L4 10.9 H12.9 L12.4 13.6 Q12.2 15.4 8.5 14.7', 1.6],
  '不': ['M1.5 2.2 H14.5 M9.6 2.3 Q7 7.7 1 11.6 M8 5 V15 M10.3 6.9 L15 11.7', 1.75],
  '稳': ['M6.1 1.3 L1.3 2.4 M1 5.7 H6.3 M3.7 2 V15 M3.6 5.9 L1 11.6 M4 7.1 L6 9.2 M9.6 1 L6.4 4.4 M8.7 2 H12.5 L10.4 4.4 M7.1 4.4 H14 V9.3 H6.9 M7.7 6.9 H14 M7 11.4 L5.9 14.1 M9 11.1 V13.8 Q9 14.8 10 14.8 H11.8 Q13 14.8 13 13.4 M10.6 10.7 L11.8 12.2 M13.5 10.9 L15 13.5', 1.22],
  '暂': ['M1 2.6 H7.2 M4 1 L1.5 5 H7.1 M5 3.9 V8.8 M1 7.7 L7.7 6.9 M7.8 8.8 Q9.3 7 9.3 4.9 V2.1 L14.1 1.2 M9.3 4.9 H15 M12.7 4.9 V8.8 M3.7 9.6 H12.7 V14.8 H3.7 Z M3.7 12.2 H12.7', 1.33],
  '无': ['M2.4 2.1 H13.6 M1 7 H15 M7.3 2.2 Q7.3 12.1 1 15 M9 7 V13.1 Q9 14.7 10.6 14.7 H13.4 Q15 14.7 15 12', 1.66],
  '间': ['M1.9 4.7 V15 M2.6 1 L4.3 3 M6.2 2 H14.1 V13.8 Q14.1 15.3 11.8 14.8 M5.3 5.4 H10.6 V12.1 H5.3 Z M5.3 8.7 H10.6', 1.47]
};
captionSet('H_', {
  BPM: ['心率', 32, 18], SPO2: ['估算血氧', 64, 18], UNIT: ['次/分', 40, 16],
  RECORDS: ['查看记录', 72, 20], HISTORY: ['健康记录', 72, 20],
  START: ['启动中', 48, 18], FINGER: ['请放上手指', 80, 18],
  MEASURING: ['测量中', 48, 18], STILL: ['请保持静止', 80, 18],
  DONE: ['已测得', 48, 18], LAST: ['上次测量', 64, 18],
  UNSTABLE: ['信号不稳', 64, 18], EMPTY: ['暂无记录', 64, 18],
  SAVED: ['已保存', 48, 18], TIME: ['时间', 32, 18],
  LOADING: ['加载中', 48, 18], RETRY: ['重试中', 48, 18], NONE: ['暂无估值', 64, 18]
}, healthGlyphs);

const strike = 'M10.2 1 Q9.1 5.6 7.2 7.9 M9.3 4.1 H15 M13.6 4.1 Q13.1 11.2 7 15 M9 5.3 Q10.3 12.1 15 15';
const statsGlyphs = {
  ...healthGlyphs,
  '近': [move + 'M14 1.2 Q11 2.2 6.8 2.4 V6.5 Q6.8 10.1 5.1 12.2 M6.8 6.1 H15 M11.5 6.1 V12.6', 1.53],
  '七': ['M1 8.1 L15 5 M6.6 1 V12.4 Q6.6 14.5 8.6 14.5 H12.6 Q14.5 14.5 14.5 11.1', 1.78],
  '天': ['M2.4 2.2 H13.6 M1 7.1 H15 M8 2.2 Q8 11.8 1 15 M8 7.1 Q10 13 15 15', 1.73],
  '累': ['M2.9 1.2 H13.1 V6.4 H2.9 Z M2.9 3.8 H13.1 M8 1.2 V6.4 M7.3 6.4 L4 8.7 L9.1 8.3 M11.1 7.2 L4.3 11.1 M1.7 11.1 L13.3 10.5 M11.6 8.5 L14.5 11.8 M8 11 V14.2 Q8 15.3 6 14.9 M4.8 12.5 L1.6 14.5 M11.1 12.2 L14.5 14.3', 1.27],
  '均': ['M1 5.7 H5.6 M3.4 1.3 V12.1 M1 13.2 L6 11 M8.7 1 Q7.3 5.2 5.7 7.1 M7.6 3.9 H14.8 L14 13.3 Q13.9 15.3 10.5 14.7 M8 6.8 L10.7 8.4 M7 12.4 L12.1 10.2', 1.54],
  '完': ['M7.1 1 L8.5 2.8 M1.6 6 V3 H14.4 V6 M4.1 6 H11.9 M1.6 9 H14.4 M6 9 Q6 13.4 1 15 M9.6 9 V13.2 Q9.6 14.6 11.1 14.6 H13.2 Q14.8 14.6 14.8 12.4', 1.53],
  '成': ['M1 15 Q3 11.9 3 7.8 V4.1 H15 M3 7.7 H7.1 L6.8 11.8 Q6.7 13.1 4.6 12.8 M9.2 1 Q9.6 11.2 13.5 14.6 Q14.8 15.5 15 12 M11.6 1 L13.3 2.7 M13.5 6.3 Q11.8 12 6.9 15', 1.43],
  '每': ['M4.8 1 Q3.4 3.9 1.3 5.3 M3.6 2.6 H14.2 M1 8.8 H15 M4.2 5 H13 L12 13.6 Q11.8 15.5 8.8 14.7 M4.2 5 L2.6 12.6 H14.3 M7.2 6.1 L8.8 7.8 M6.7 9.9 L8.5 11.5', 1.41],
  '取': ['M1 1.9 H8 M2.2 1.9 V12.3 M6.7 1.9 V15 M2.2 5.2 H6.7 M2.2 8.5 H6.7 M1 12.9 L8 11.1 M8.5 3.8 H14.6 Q13.7 11.7 8.1 15 M9.3 4 Q10.1 11.6 15 15', 1.45],
  '消': [water + 'M6 1.9 L7.9 4.4 M10.2 1 V6 M14.5 1.8 L12.6 4.4 M6.2 15 V6 H14.1 V13.7 Q14.1 15.4 11.7 14.7 M6.2 8.9 H14.1 M6.2 11.7 H14.1', 1.45],
  '失': ['M4.5 1.7 Q3.8 4.8 2 6.5 M3.8 4 H13.7 M1 8.1 H15 M8 1 V5.1 Q8 12.2 1 15 M8 8.1 Q10.3 13 15 15', 1.58],
  '败': ['M1.6 10.7 V1.8 H6.4 V10.6 M4 4.6 V8.6 Q4 13 1 15 M4.4 11.3 L6.7 13.9 ' + strike, 1.4],
  '达': [move + 'M5.7 5 H14.9 M10.2 1 Q10.6 9 5.3 12.2 M10.3 6.4 L14.9 12.1', 1.55],
  '秒': ['M6.2 1.3 L1.2 2.5 M1 5.9 H6.5 M3.8 2 V15 M3.8 6 L1 11.9 M4 7 L6.4 9.4 M8.7 4 L7.3 8.1 M11.1 1 V9 M13.3 3.9 L15 7.3 M14.5 9 Q12.1 13.7 6.8 15', 1.44]
};
captionSet('S_', {
  TODAY: ['今日统计', 72, 20], WEEK: ['近七天', 54, 20], TOTAL: ['七天累计', 64, 18],
  AVG: ['日均', 30, 16], DAYS: ['天', 16, 16], RATE: ['完成', 30, 16],
  GOAL: ['每日目标', 72, 20], CANCEL: ['取消', 36, 20], SAVE: ['保存', 36, 20],
  FAILED: ['保存失败', 64, 18], REACHED: ['今日目标已达成', 112, 20],
  SEC: ['秒', 16, 16]
}, statsGlyphs);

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
