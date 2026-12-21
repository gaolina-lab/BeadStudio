// Original starter grid masters for BeadStudio. Run with node tools/collection.cjs
// (build-time dependency: sharp). The shipped app only uses the small colour grids.
const fs = require('node:fs'), path = require('node:path');
const sharp = require('sharp');
const works = [];
let w, h, layers, palette;
function begin(name,width,height,swatches) {
  w=width;h=height;palette=swatches.split(' ').map(v=>'#'+v);layers=[];
  works.push({name,w,h,palette,layers});
}
const paint=(c,s,n)=>' fill="'+(c?palette[c-1]:'none')+'"'+
  (s?' stroke="'+palette[s-1]+'" stroke-width="'+n+'" stroke-linejoin="round" stroke-linecap="round"':'');
function P(c,d,s=0,n=1){layers.push('<path d="'+d+'"'+paint(c,s,n)+'/>' )}
function L(s,d,n=1){P(0,d,s,n)}
function E(c,x,y,rx,ry=rx,s=0,n=1){layers.push('<ellipse cx="'+x+'" cy="'+y+'" rx="'+rx+'" ry="'+ry+'"'+paint(c,s,n)+'/>' )}
function R(c,x,y,a,b,r=0){layers.push('<rect x="'+x+'" y="'+y+'" width="'+a+'" height="'+b+'" rx="'+r+'"'+paint(c,0)+'/>' )}
function group(t,fn){layers.push('<g transform="'+t+'">');fn();layers.push('</g>')}
function mirror(fn){fn();group('translate('+w+' 0) scale(-1 1)',fn)}
function frame(outline,fn){
  layers.push('<defs><clipPath id="land"><path d="'+outline+'"/></clipPath></defs><g clip-path="url(#land)">');
  fn();layers.push('</g>');L(1,outline,1.25)
}
function pine(c,x,y,z){group('translate('+x+' '+y+') scale('+z+')',()=>{
  P(c,'M0 -12 L-2.5 -7 H-1 L-3 -4 H-1.3 L-4 -1 H-0.5 V0 H.5 V-1 H4 L1.3 -4 H3 L1 -7 H2.5Z');
})}
function sparkle(c,x,y,r=2){L(c,'M'+(x-r)+' '+y+'h'+(2*r)+'M'+x+' '+(y-r)+'v'+(2*r),1.1)}
// 01 · Lighthouse inside a weathered roundel.
begin('暮海灯塔',38,38,'1e2442 36446a 61669a a77ba1 f48a78 ffbc78 ffe1a2 fff2cd 277596 45b3ba c4eee0 c4463b');
frame('M19 1 A18 18 0 1 1 18.99 1Z',()=>{
  R(3,0,0,38,11);R(4,0,11,38,4);R(5,0,15,38,5);R(6,0,20,38,4);
  E(7,13,19,6.5);E(8,13,19,5.3);
  P(5,'M0 10H8L10 9H16L19 11H9L8 12H0Z M29 12H37V15H26Z');
  L(1,'M8 8L10 9.5L12 8M15 6L16.5 7L18 6');
  P(2,'M0 21L4 18L9 21L16 23H0Z M26 20L36 17L38 24H26Z');
  R(9,0,22,38,16);R(2,0,29,38,9);
  P(1,'M0 33L8 31H16L21 29L32 30L37 28V38H0Z');
  L(10,'M2 24h8M5 27h10M9 30h12M13 33h12M17 35h4M20 24h12');
  L(7,'M10 22.5h7M12 24.5h4M9 26.5h5M14 28.5h4M12 30.5h2');
  P(1,'M13 31L16 27L20 26L22 22L31 21L34 18H39V38L30 32L21 31Z');
  P(2,'M17 28L23 24L30 23L27 26L32 28L23 27L20 30Z');
  P(8,'M23 12H27L29 23H21Z',1,1.45);
  P(12,'M23 14H27L27.5 17H22.5ZM22 20H28V22H22Z');
  R(1,21,11,8,2);R(1,22,8,6,4);R(7,23,9,4,2);
  P(1,'M21 8L25 4.8L29 8Z');R(1,24.4,4,1.2,3);
  L(11,'M2 28L6 29L9 28M18 27L21 26M26 31h3');
});
// 02 · Curved laminated pastry.
begin('黄油可颂',34,24,'592929 954125 c06029 ea862d f5a941 ffc961 ffe4a0 fff2d0');
P(3,'M3 21 Q0 17 3 11L6 9L8 6L12 5Q13 2 17 2Q21 2 22 5L26 6L28 9L31 11Q34 17 31 21Q30 23 27 21L22 16Q17 15 12 16L7 21Q4 23 3 21Z',1,1.6);
mirror(()=>{
 P(5,'M3 19Q1 14 5 11L8 12L8 17L5 21Z');
 L(2,'M3 17L7 18M4 14L8 15',1.1);
 P(4,'M6 9L10 7L13 15L8 19Q6 16 6 9Z',1);
 P(7,'M7 11L9 9L11 11L8 15Z');
 P(5,'M8 6L13 4L16 15L11 17Q10 10 8 6Z',1);
 P(7,'M10 7L13 5L14 8L11 11Z');
 L(3,'M12 13L14 11');
});
P(5,'M12 4Q17 0 22 4L20 13Q19 16 14 14Z',1,1.35);
P(6,'M13 5Q16 2 21 4L20 9L14 11Z');L(8,'M14 6L17 4L20 5',1.4);
L(3,'M15 13L19 11M14 4L14 8M20 7L20 10');
// 03 · A perforated travel stamp and a Tuscan hill town.
begin('托斯卡纳邮票',34,42,'4d3544 fff1c8 e5bf8e 79bfc2 94d2c3 e6e7ad ffd273 e17849 b34134 993e36 697947 134b4c 28715a fff8e1');
R(2,1,1,32,40,1);R(3,2,2,30,38);R(2,3,3,28,36);R(1,4,4,26,31);
R(4,5,5,24,21);R(5,5,11,24,6);R(6,5,16,24,4);R(7,5,20,24,5);
E(14,20,13,4);L(14,'M5 9h5l2 1h3M23 15h5M9 14h3');
P(11,'M5 23Q14 17 29 21V34H5Z');
R(10,8,19,12,6);R(2,9,20,5,5);R(8,14,20,5,5);
P(9,'M7 20L11 17H17L20 20Z');R(1,11,22,1,3);R(1,16,21,1,2);
R(2,13,14,4,5);P(9,'M12 14L15 10L18 14Z');R(1,14,15,1,2);
P(13,'M5 28Q13 21 29 25V34H5Z');P(12,'M5 26Q16 28 22 34H5Z');
P(7,'M17 24Q32 27 19 29Q12 31 21 34H25Q15 31 24 29Q33 26 17 24Z');
for(const [x,y,z] of [[7,29,6],[10,31,4],[25,26,9],[28,26,6]])E(12,x,y-z/2,1.2,z/2);
R(9,5,36,8,1);R(1,15,36,6,1);R(12,23,36,6,1);
for(let t=3;t<32;t+=4){E(0,t,1,1.25);E(0,t,41,1.25)}
for(let t=3;t<40;t+=4){E(0,1,t,1.25);E(0,33,t,1.25)}
// 04 · Jade gorge. Layered mineral greens, river and a small sail.
begin('千里青绿',48,32,'153e48 205558 35777b 43918d 70b2a0 aed6b6 f4e8c2 ed734a f9d582 fff8d8 183347');
frame('M3 1H45Q47 1 47 3V29Q47 31 45 31H3Q1 31 1 29V3Q1 1 3 1Z',()=>{
 R(7,0,0,48,32);E(8,31,8,4.3);
 P(6,'M0 15L10 8L15 13L22 7L25 11L28 10L32 13L38 8L48 15V32H0Z');
 P(5,'M0 9L5 6L8 6L12 13L16 15L21 12L25 15L32 18L39 12L45 10L48 13V32H0Z');
 P(4,'M0 14L6 12L9 17L12 15L15 9L17 6L20 10L21 14L24 16L27 18H39L48 14V32H0Z');
 P(3,'M3 20L10 17L12 18L15 14L17 7L17 15L20 17L20 19L26 20Z');
 P(7,'M-1 15L10 15L15 16H8L11 17H0Z M24 13H43L35 14L31 15Z');
 P(6,'M14 18H48V32H0V26L11 24L29 21Z');
 P(2,'M28 20L31 17L33 16L36 10L39 6L41 8L42 12L48 13V25Z');
 P(4,'M31 19L36 12L39 7L38 14L34 18Z');
 P(1,'M48 12L43 15L40 20L35 21L32 24L48 27Z');
 P(2,'M0 9L4 13L7 14L11 18L15 20L20 21L9 24L0 24Z');
 P(1,'M0 17L8 21L11 22L0 24Z M0 24L9 26L15 25L24 27L16 29L13 32H0Z');
 P(11,'M0 23L5 26L10 27L12 32H0Z M48 24L37 26L33 30L24 32H48Z');
 L(10,'M16 23h7M23 25h10M18 28h3M24 30h8M32 22h3');
 P(8,'M28 19L28 24H25Z');R(1,25,24,6,1);
 for(const v of [[3,26,1],[7,29,.8],[42,29,1.2],[46,28,1.6],[37,31,.62]])pine(11,...v);
 L(1,'M23 5l1.5 1 1.5-1M12 5l1 1 1-1',.8);
});
// 05 · A slice of pizza with basil, olive and a long cheese pull.
begin('窑烤披萨',30,32,'57282b 8a3924 cd6128 e99a3c ffca57 ffe898 fff6cd b72b2e ef5340 367244 7ebe52 462338');
P(5,'M3 9Q13 -1 28 7L14 29L11 27L6 13Z',1,1.6);
P(8,'M5 11Q14 4 26 9L23 15L20 17L15 26L11 24Z');
P(6,'M6 11L24 9L24 13L20 17L19 22Q17 24 17 20L14 26V30Q12 32 12 28L10 22L9 18Z',2,1);
P(4,'M2 9Q8 -1 22 3Q31 5 27 11Q25 12 22 9Q13 6 6 13Q2 14 2 9Z',1,1.5);
L(6,'M4 9Q10 2 20 4L26 7',1.6);
for(const [x,y] of [[7,9],[12,6],[19,6],[24,8],[11,19],[17,13]])R(2,x,y,1.5,1.3);
for(const [x,y] of [[11,13],[20,11],[14,20]]){
 E(8,x,y,3);E(9,x,y-.5,2.3);R(7,x-1,y-1,1,1)
}
P(10,'M11 16Q6 15 7 10Q12 11 11 16ZM16 18Q19 13 22 15Q20 19 16 18Z');
L(11,'M8 12L10 14M18 17L20 16');
for(const [x,y] of [[15,11],[13,16],[17,20]]){E(12,x,y,1.7);E(5,x,y,.75)}
// 06 · Mother of pearl and a scalloped shell.
begin('蔷薇珍珠贝',39,35,'612f56 9b4868 c35a80 f5839d ffabae ffd4c7 fff6d9 b889bb a3b1df 515885 ffc65e ffffff');
P(4,'M19 27 Q8 26 4 18 Q0 14 4 11 Q3 6 9 6 Q10 2 15 4 Q19 0 24 4 Q28 2 30 6 Q36 6 35 11 Q39 14 35 18 Q31 26 19 27Z',1,1.6);
mirror(()=>{
 P(6,'M18 23Q9 10 11 5Q13 4 15 5Z M15 21Q7 9 5 10Q4 13 15 21Z');
 P(3,'M16 23L9 6L17 17Z M15 23L4 12L13 18Z M18 20L15 5L19 15Z');
 L(2,'M5 15Q8 18 12 20M10 8L15 18');
});
P(6,'M16 5Q19 1 23 5L20 19Z');
E(1,19.5,23,16,6); E(2,19.5,22.8,14.75,4.75);
E(8,19.5,18,8,8,1,1.3);E(9,19.5,17,7.3);E(7,18.5,16,6.5);
E(6,20,17,4.5);E(7,19,16,4.1);E(12,16.2,13.8,2.2);E(12,21.2,16.3,1.1);
P(4,'M3 22Q17 28 36 22Q34 28 30 28Q29 31 26 30Q23 34 19.5 32Q16 34 13 30Q9 31 8 28Q5 28 3 22Z',1,1.5);
mirror(()=>{P(2,'M10 25L13 30L14 26Z M16 26L18 32L19 26Z');P(6,'M5 23L9 26L8 24Z M12 25L16 30L15 25Z')});
L(7,'M4 22Q19.5 27 35 22',1.5);sparkle(11,4.5,4.5,2);sparkle(11,34.5,4.5,2);
// 07 · Spring on Lake Kawaguchi.
begin('樱映富士',48,40,'392d4b 334677 5275ae 84b3d0 99d4d7 d2e8dd fff4de ffc39d e55356 992f56 f18ba9 fbcacc 547a95');
frame('M1 34V6Q1 1 6 1H42Q47 1 47 6V34Q47 39 42 39H6Q1 39 1 34Z',()=>{
 R(5,0,0,48,40);R(6,0,8,48,13);R(8,0,15,48,9);
 E(9,34,10,5.7);L(7,'M14 12h11M32 13h12M16 6h5M27 8h4',1.3);
 P(3,'M0 26L13 20L22 11H26L34 19L48 25Z');
 P(2,'M21 11H25L23 17L21 18L20 22L16 23L12 25H0L13 20Z');
 P(4,'M24 12L25 17L31 22H29L39 24H44L32 18L26 11Z');
 P(7,'M15 18L21 10H26L34 19L29 16L30 18L26 15L25 17L24 14L21 18L22 15L19 17L20 14Z');
 P(13,'M0 18L5 17L9 21L14 23L19 24L32 22L38 21L43 18L48 20V28H0Z');
 P(1,'M0 21L13 24L23 26L29 25L33 23L35 24L41 20L48 18V28H0Z');
 R(3,0,27,48,14);R(4,0,28,48,5);R(5,0,28,48,3);
 P(3,'M11 28L23 36L35 28Z');L(7,'M15 31h6M24 33h5M10 29h3M32 30h8M28 28h5M35 35h6');
 P(1,'M1 0H6L9 6L15 8L19 8L13 10L7 8L4 12L0 17Z M0 33L7 36L17 40H0Z M48 25L43 28L41 35L36 40H48Z');
 for(const [x,y,r] of [[5,4,3],[10,5,3],[12,2,3],[16,4,2],[5,12,3],[10,10,2],[3,17,2],[43,33,3],[46,28,3],[40,37,3],[8,37,2]]){
    E(10,x,y,r+.7);E(11,x,y-.8,r);E(12,x-.5,y-1.2,r*.7);R(7,x-1,y-2,1.6,1.5);
 }
 for(const [x,y] of [[11,14],[38,28],[19,34],[27,36],[33,34]])R(12,x,y,1.8,1.3);
});
// 08 · Last light on an alpine summit.
begin('日照金山',46,36,'241e3d 413563 776494 a0849a e38b78 ffad68 ffd57a fff0bf e97238 b94836 29354a 0f2635');
frame('M2 2H44V34H2Z',()=>{
 R(2,0,0,46,36);R(3,0,5,46,15);R(4,0,9,46,9);R(5,0,12,46,7);
 E(7,12,13,5.7);E(8,12,13,4.5);L(8,'M30 8h6M37 6h4M4 11h5');
 P(4,'M0 18L6 12L14 19L19 14L30 20L37 10L42 15L46 13V32H0Z');
 P(1,'M-1 22L6 16L10 17L15 10L17 13L20 12L25 4L30 14L33 12L38 18L42 15L46 20V36H0Z');
 P(6,'M3 21L15 10L17 14L20 12L25 4L22 17L21 14L15 21L16 16L10 20L10 18Z');
 P(7,'M10 15L15 10L13 16L14 14L18 15L24 6L18 18L20 13L17 16L15 13Z');
 P(8,'M16 16L25 4L24 9L22 9L21 13L20 12L17 17Z');
 P(10,'M25 4L30 15L27 13L27 17L24 10Z M20 17L14 24L20 20L23 14Z M29 18L33 12L38 18L34 16L35 20Z');
 P(7,'M27 19L33 12L32 17L31 16L30 19Z M38 20L42 15L44 18L42 17Z');
 P(3,'M10 27L20 21L18 26L26 15L24 22L27 20L23 26L39 22L45 36H1Z');
 P(12,'M1 19L12 25L19 29L29 26L37 21L46 23V36H0Z');
 for(const t of [[5,30,1.25],[10,29,.68],[16,32,.7],[40,28,1],[36,28,.63],[32,29,.45],[44,29,1.45]])pine(12,...t);
 P(5,'M13 29H34L28 30L34 31L37 33H9L16 31Z');
 L(7,'M21 29h5M19 31h7M21 33h5'); L(3,'M8 31h7M26 30h4M34 32h4');
});
// 09 · Winged black cat in profile, a crescent around its tail.
begin('星翼玄猫',41,42,'191931 34365a 50507c 907ab0 c9b3da ead9ec fff4de ffcd65 df834b 86dbcb');
E(8,21,21,17);E(0,24,17,16.5);
mirror(()=>{
 P(6,'M18 23C10 23 6 18 2 11Q0 19 5 23L3 23Q6 28 10 28L8 30Q14 32 19 27Z',1,1.2);
 P(7,'M2 13Q4 22 16 24Q7 21 2 13ZM5 22Q11 27 17 26L10 26Z');
 P(4,'M3 19Q8 24 13 25Q7 24 6 23L7 25Z M8 26L17 27L13 30Z');
});
P(1,'M12 35Q10 26 17 20Q13 18 14 14L13 6L19 10L24 9L29 5L28 14L30 16L26 20L23 21Q30 25 27 34L28 37H13Z');
P(2,'M14 34Q13 26 20 22L24 23Q19 28 20 34Z M16 17L15 10L19 12L24 10L19 15Z');
P(4,'M15 9L18 12H16Z M25 11L28 8L27 12Z');
P(8,'M21 15L26 14L24 17H22Z');R(1,23,14,1,2);
L(8,'M17 21Q22 22 25 20',1.35);E(10,22,23,1.65);
L(1,'M19 35C32 42 39 31 34 27Q31 25 31 29',3.25);
L(3,'M22 36Q30 39 34 34',1.1);
L(8,'M18 5Q21 3 24 5Q21 7 18 5Z',1.25);
sparkle(8,6.5,8.5);sparkle(8,33.5,6.5,2.5);sparkle(8,32.5,15.5,1);
// 10 · Blue morpho with bilateral wing veins.
begin('蓝闪蝶',44,34,'16233a 193661 3153a3 117ac0 16b9de 78e5fa d6faff fdca6d 874c87');
mirror(()=>{
 P(1,'M22 15Q14 3 3 2Q-1 5 4 13L7 18L4 23Q4 30 12 30L15 33L16 29L20 26Z');
 P(3,'M20 16Q14 6 4 4L6 12L10 17L7 22L9 28L14 29L20 23Z');
 P(4,'M20 16L12 8L6 6L9 13L12 18L9 23L14 27L20 22Z');
 P(5,'M20 16L12 10L8 8L12 15L16 17L11 20L11 24L14 25L19 21Z');
 P(6,'M19 17L13 13L13 15L18 18L13 22L15 23Z');
 L(1,'M21 18L7 17M20 17L7 10M21 18L9 28M19 20L15 29M7 5L11 14L10 17L8 20M19 14L14 11L12 7',1.05);
 L(2,'M20 19L8 21M17 17L11 15M19 18L14 24',.8);
 L(1,'M22 14Q21 10 18 8',1.2);E(1,17.7,7.7,1.05);
 for(const [x,y] of [[3,5],[4,8],[5,11],[7,14],[6,20],[6,24],[8,27],[12,29]])E(7,x,y,.92);
 for(const [x,y] of [[10,25],[13,27],[16,26]])E(8,x,y,.83)
});
E(1,22,19,1.8,8);R(2,21,14,2,6);R(7,21,13,2,1);

// Choose the dominant exact swatch, never an antialiased edge colour.
async function grid({name,w,h,palette,layers}){
  const k=7, svg='<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 '+w+' '+h+'" width="'+(k*w)+'" height="'+(k*h)+'">'+layers.join('')+'</svg>';
  const pixels=await sharp(Buffer.from(svg)).ensureAlpha().raw().toBuffer();
  const table=new Map(palette.map((c,i)=>[parseInt(c.slice(1),16),i+1]));
  const rows=[],keys='.ABCDEFGHIJKLMNOPQRSTUVWXYZ',seen=new Set();
  const data=Buffer.alloc(w*h*4);
  for(let y=0;y<h;y++){
    let row='';
    for(let x=0;x<w;x++){
      const counts=new Float64Array(palette.length+1);
      for(let j=0;j<k;j++)for(let i=0;i<k;i++){
        const a=((k*y+j)*k*w+k*x+i)*4;
        const id=pixels[a+3]<127?0:table.get(pixels.readUIntBE(a,3));
        if(id!==undefined)counts[id]+=i>=2&&i<=4&&j>=2&&j<=4?2:1;
      }
      let best=counts.indexOf(Math.max(...counts));
      if(name==='托斯卡纳邮票' && (([1,w-2].includes(x)&&[2,3].includes(y%4))||([1,h-2].includes(y)&&[2,3].includes(x%4))))best=0;
      if(name==='星翼玄猫'&&best===8&&Math.hypot(x+.5-24,y+.5-17)<16.5&&y>=8&&
        !(y>=14&&y<=17&&x>=20&&x<26)&&!(y>=19&&y<=22&&x>14&&x<=25)&&x>7&&x<32)best=0;
      row+=keys[best];
      if(best){
        seen.add(best);
        data.writeUIntBE(parseInt(palette[best-1].slice(1),16),(y*w+x)*4,3);data[(y*w+x)*4+3]=255;
      }
    }
    rows.push(row);
  }
  console.log(name,w+'x'+h,seen.size,rows.join('').replaceAll('.','').length);
  const cols=palette.map(c=>'0x'+c.slice(1)).join(',');
  const cpp='    artwork(QStringLiteral("'+name+'"), '+w+', '+h+', {'+cols+'},\n        "'+rows.join('"\n        "')+'"),';
  const scaled=await sharp(data,{raw:{width:w,height:h,channels:4}}).resize(226,204,{fit:'contain',background:'#00000000',kernel:'nearest'}).png().toBuffer();
  return {cpp,scaled};
}
(async()=>{
  const entries=await Promise.all(works.map(grid));
  fs.writeFileSync(path.join(__dirname,'../src/pattern_collection.inc'),
    '// Generated from tools/collection.cjs. A dot is empty, A is swatch 1.\n'+entries.map(e=>e.cpp).join('\n')+'\n');
  if(process.argv[2])await sharp({create:{width:1200,height:454,channels:3,background:'#ede8e0'}})
    .composite(entries.map(({scaled},i)=>({input:scaled,left:i%5*240+7,top:Math.floor(i/5)*227+11})))
    .png().toFile(process.argv[2]);
})().catch(e=>{console.error(e);process.exitCode=1});
