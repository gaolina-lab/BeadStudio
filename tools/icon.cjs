// Procedural master for the six-petal fuse-bead icon.
// Build-time only: node tools/icon.cjs with sharp in node_modules.
const fs = require('node:fs'), path = require('node:path');
let sharp;
try { sharp = require('sharp'); } catch {
  sharp = require(path.join(path.dirname(process.execPath), '../node_modules/sharp'));
}
const out = path.join(__dirname,'../assets/icons');
fs.mkdirSync(out,{recursive:true});
// Same 7 physical bead centres and shell profile as flowerIcon / BeadArt.
// The asset compiler samples the material at high resolution; the program
// draws its own copy at runtime and never loads these PNGs for the UI.
const centres = [[14,-96],[90,-36],[76,60],[-14,96],[-90,36],[-76,-60],[0,0]];
const limit = x => Math.max(0,Math.min(1,x));
const byte = x => Math.round(255*limit(x/255));
const gaussian = x => Math.exp(-.5*x*x);
const falloff = (x,y,r,b) => .5-.5*Math.tanh((Math.sqrt(x*x+y*y)-r)/b);
const lx = Math.sin(.715), ly = Math.cos(.715);
const materials = [[255,245,218],[255,190,36]].map(color => {
  const gray = (11*color[0]+16*color[1]+5*color[2])/32;
  const pale = limit((gray-157)/98);
  return { body:color.map(c=>1.16*c-.16*gray), tint:[112*pale,41*pale-9,-33*pale-16] };
});

function render(size,small) {
  const pixels = Buffer.alloc(size*size*4);
  const inner = small ? .235 : .214, outer=.489, axis=.944;
  for(let row=0;row<size;row++){
    const py=((row+.5)/size-.445)*3.48;
    for(let col=0;col<size;col++){
      const px=((col+.5)/size-.47)*3.48;
      const at=(row*size+col)*4;
      let transmission=1, hit=-1, x=0,y=0,r=0,v=0;
      for(let k=0;k<centres.length;k++){
        const u=px-centres[k][0]/100, w=py-centres[k][1]/100;
        if(Math.abs(u)>1.5||Math.abs(w)>1.5)continue;
        const height=(w+.075*.47)/axis, dist=Math.sqrt(u*u+height*height);
        if(dist<=outer||(w>0&&Math.abs(u)<=outer&&w<Math.sqrt(outer*outer-u*u)*axis+.075*.53)){
          hit=k;x=u;y=w;r=dist;v=height;
        } else if(hit<0){
          const contact=falloff(u-.055,w-.085,.479,.085);
          const cast=falloff(u-.21,w-.28,.475,.285);
          const ambient=falloff(u-.38,w-.45,.50,.355);
          transmission*=(1-contact*.47)*(1-cast*.38)*(1-ambient*.285);
        }
      }
      if(hit<0){
        const fade=limit((.50-Math.hypot((row+.5)/size-.5,(col+.5)/size-.5))/.105);
        const opacity=Math.round((1-transmission)*255*fade*fade*(3-2*fade));
        if(opacity){
          pixels[at]=97;pixels[at+1]=47;pixels[at+2]=12;pixels[at+3]=opacity;
        }
        continue;
      }
      const axial=(-lx*x-ly*v)/Math.max(.00001,r);
      let diffuse,warm,shine;
      if(r>outer){
        const depth=(y+.075*.47-Math.sqrt(outer*outer-x*x)*axis)/.075;
        diffuse=.735-.19*depth-.135*(x/outer)+.08*gaussian((x+.31)/.13);
        warm=.62;
        shine=.23*gaussian((x+.30)/.037)+.095*gaussian((x-.34)/.036);
      } else if(r<inner){
        const depth=r/inner;
        const aperture=Math.hypot(x-.008,(y-.02)/axis)/inner;
        diffuse=aperture<.65 ? .285+.12*aperture+.072*(1-axial) : .195+.17*(1-axial)+.10*(1-depth);
        warm=aperture<.65 ? .89 : .86;
        shine=.27*gaussian((depth-.93)/.088)*Math.max(0,-axial);
        if(small){diffuse*=.73;warm*=.67;}
      } else {
        const t=2*(r-inner)/(outer-inner)-1, edge=Math.abs(t);
        const radial=t*(.16+.76*edge**3), nz=Math.sqrt(1-radial*radial);
        const light=Math.max(0,.66*nz+.751*axial*radial);
        const half=limit(.911*nz+.412*axial*radial);
        const key=Math.max(0,axial), fill=Math.max(0,-axial);
        diffuse=.695+.45*light+.142*axial-.086*edge**5;
        warm=.56*(1-light)+.025;
        const arc=key**2.5*gaussian((t-.715)/.15);
        const lip=fill**2*gaussian((t+.76)/.145);
        const glint=gaussian((x+.326)/.052)*gaussian((v+.272)/.045);
        const rim=fill**4*gaussian((t-.725)/.135);
        shine=Math.min(.97,.175*half**23+.3*half**170+.83*arc+.47*lip+.63*glint+.36*rim);
      }
      const material=materials[hit===6?1:0];
      for(let c=0;c<3;c++){
        const base=material.body[c]*diffuse+warm*material.tint[c];
        pixels[at+c]=byte(base+(255-base)*shine);
      }
      pixels[at+3]=255;
    }
  }
  return sharp(pixels,{raw:{width:size,height:size,channels:4}});
}
(async()=>{
  const sizes=[16,20,24,32,40,48,64,128,256,512,1024],images={};
  const master=render(1536,false),compact=render(384,true);
  for(const s of sizes)images[s]=await (s<=32?compact:master).clone()
    .resize(s,s,{kernel:'lanczos3'}).png({compressionLevel:9}).toBuffer();
  fs.writeFileSync(path.join(out,'flower.png'),images[512]);
  const win=sizes.filter(s=>s<=256),header=Buffer.alloc(6+16*win.length);
  header.writeUInt16LE(1,2);header.writeUInt16LE(win.length,4);
  let position=header.length;
  win.forEach((s,i)=>{
    const off=6+16*i;
    header[off]=header[off+1]=s&255;
    header.writeUInt16LE(1,off+4);header.writeUInt16LE(32,off+6);
    header.writeUInt32LE(images[s].length,off+8);header.writeUInt32LE(position,off+12);
    position+=images[s].length;
  });
  fs.writeFileSync(path.join(out,'flower.ico'),Buffer.concat([header,...win.map(s=>images[s])]));
  const chunk=(tag,data)=>{const h=Buffer.alloc(8);h.write(tag,0);h.writeUInt32BE(data.length+8,4);return Buffer.concat([h,data]);};
  const mac={icp4:16,icp5:32,icp6:64,ic07:128,ic08:256,ic09:512,ic11:32,ic12:64,ic13:256,ic14:512,ic10:1024};
  fs.writeFileSync(path.join(out,'flower.icns'),chunk('icns',Buffer.concat(Object.entries(mac).map(([tag,s])=>chunk(tag,images[s])))));
})().catch(e=>{console.error(e);process.exitCode=1});
