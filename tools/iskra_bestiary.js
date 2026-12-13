// These parts are compiled into the same 8-pose sheet as the guardian.
// Only the offline atlas compiler needs the original paintings.
const parts = {};
async function loadPaintedParts(pngs) {
  async function decode(data) {
    const image = new Image();
    image.src = 'data:image/png;base64,' + data;
    await image.decode();
    return image;
  }
  const [beasts,core,fauna,relics,pack] = await Promise.all([pngs.hunters,pngs.core,pngs.fauna,pngs.relics,pngs.pack].map(decode));
  // Trim each quadrant on its alpha silhouette. Pre-filter at double the
  // final frame size to preserve the light along the mandibles and bevels.
  function part(src,col=0,row=0,columns=2,rows=2,narrow=false) {
    const w=src.width/columns, h=src.height/rows;
    const tmp=makeCanvas(w,h), c=tmp.getContext('2d');
    c.drawImage(src,col*w,row*h,w,h,0,0,w,h);
    const rgba=c.getImageData(0,0,w,h).data;
    let x0=w, y0=h, x1=0, y1=0;
    for(let y=0;y<h;y++)for(let x=0;x<w;x++){
      if(rgba[(y*w+x)*4+3]<128)continue;
      x0=Math.min(x,x0);x1=Math.max(x,x1);
      y0=Math.min(y,y0);y1=Math.max(y,y1);
    }
    const sw=x1+1-x0, sh=y1+1-y0;
    if(sw<w*(narrow?.30:.6) || sh<h*.55)throw Error('Missing sprite in illustrated bestiary');
    const card=makeCanvas(192,Math.round(192*sh/sw)), dst=card.getContext('2d');
    dst.imageSmoothingQuality='high';
    dst.drawImage(tmp,x0,y0,sw,sh,0,0,card.width,card.height);
    return card;
  }
  for(const [i,name] of ['Heart','Lamp','Prism','Fire'].entries())
    parts[name]=part(relics,i%2,i>>1,2,2,name==='Prism');
  // Transparent gutters are slightly offset from the geometric thirds.
  if(pack.width!==1254 || pack.height!==1254)throw Error('Unexpected monster pack dimensions');
  ['Moss','Cyclops','Toadstool','Hound','Cinder','Scarab','Orchid','Piranha','Aurelia'].forEach((kind,i)=>{
    const row=Math.floor(i/3),col=i%3, edges=[[0,422,823,1254],[0,418,826,1254],[0,422,822,1254]][row];
    const x=edges[col],y=[0,416,810][row], w=edges[col+1]-x,h=[416,810,1254][row]-y;
    const cell=makeCanvas(w,h);
    cell.getContext('2d').drawImage(pack,x,y,w,h,0,0,w,h);
    parts[kind]=part(cell,0,0,1,1);
  });
  parts.Beetle=part(beasts,0,0);
  parts.Stonebug=part(beasts,1,0);
  parts.Thornbug=part(beasts,0,1);
  parts.Roll=part(beasts,1,1);
  parts.Core=part(core,0,0,1,1);
  ['Thistle','Jelly','Minnow','Owl','Mask','Herald'].forEach((kind,i)=>{
    parts[kind]=part(fauna,i%3,Math.floor(i/3),3,2);
  });
}

function hunterFeet(angle, near, kind, shoulder) {
  const edge=kind==='Beetle'?'#ad8dba':kind==='Thornbug'?'#9ebeb3':'#bcb8c0';
  const base=kind==='Beetle'?'#4b325d':kind==='Thornbug'?'#29534e':'#504c58';
  // Near and far legs form opposed tripods. The planted toes move back
  // through the stance and only leave the floor during the recovery.
  for(let i=0;i<3;i++) {
    const phase=angle+i*Math.PI+(near?0:Math.PI);
    const lift=Math.max(0,-Math.sin(phase));
    const shift=Math.cos(phase);
    const x=16.5+i*11.75+(near?-1:4);
    const y=shoulder-3;
    const foot=x+(i-1)*4+shift*6.7;
    const ground=(near?61.5:59.5)-lift*7;
    const knee=x+(i-1)*5+shift*3.1;
    const high=shoulder+3-lift*4;
    const joint=gradient(knee-1,high-3,knee+2,ground,
      [[0,near?edge:'#666680'],[.32,near?base:'#262635'],[1,'#141221']]);
    // Thigh, tibia, and a hooked articulated toe. The shadow-side pair
    // stays behind the abdomen and is visible in the gaps of the stride.
    line(x,y,knee,high,'#110e18',6);
    line(x,y,knee,high,near?base:'#272033',3.3);
    const sign=i===0?-1:1;
    poly([[knee-3,high-1],[knee+3,high-1],[foot+1.6,ground-1],[foot+3.3,ground],
          [foot-1.6,ground+1],[foot-2.2,ground-2]],'#120e1c');
    poly([[knee-2,high],[knee+2,high-1],[foot+.5,ground-2],[foot-1,ground-2]],joint);
    ellipse(knee,high,2.6,2.4,joint);
    if(near){
      line(knee-1.4,high-.7,knee+.2,high-1.1,edge,1);
      poly([[foot-1.1,ground-2.7],[foot+1,ground-2.2],[foot+sign*3.5,ground+.2],
            [foot-.6,ground-.3]],'#dfb48b');
    }
  }
}

function hunter(kind,p) {
  ctx.save();
  ctx.imageSmoothingQuality='high';
  if(kind==='Roll'){
    ctx.translate(32,34.4);ctx.rotate(p);
    ctx.drawImage(parts.Roll,-27.5,-27.5,55,55);
    ctx.restore();return;
  }
  const w=kind==='Beetle'?56:57;
  const h=kind==='Thornbug'?48:kind==='Stonebug'?43:44;
  const heave=1.1*Math.cos(2*p);
  const base=50.3+heave;
  hunterFeet(p,false,kind,base);
  ellipse(29,base-3,20,7,'#151020');
  ctx.save();
  ctx.translate(32+.72*Math.sin(p),base);
  ctx.rotate(.035*Math.sin(p+.32));
  ctx.drawImage(parts[kind],-w/2,-h,w,h);
  // Keep the fire inside the eye sockets, even on a bright mountain sky.
  const eyes = {Beetle:[.62,.58,.82,.59],Stonebug:[.66,.61,.88,.62],
                Thornbug:[.69,.62,.9,.64]}[kind];
  ctx.globalCompositeOperation='lighter';
  for(let i=0;i<4;i+=2){
    const x=(eyes[i]-.5)*w, y=(eyes[i+1]-1)*h;
    glow(x,y,6,'#ff4400b0',.55+.25*Math.sin(p));
    ellipse(x,y+.4,i?1.1:1.55,1,'#ffcf60b0',i?-.64:.43);
  }
  ctx.restore();
  hunterFeet(p,true,kind,base);
  ctx.restore();
}


// The hunting pack is deliberately identifiable by silhouette. Keep the
// blade-backed silhouette reserved for spiked crawlers and hide their
// crowns while rolled up. Eyes are measured in trimmed image coordinates.
const packBodies={
  Moss:[57,45,'#ffb122',.76,.50,.92,.52],
  Cyclops:[54,46,'#24ffef',.73,.48],
  Toadstool:[59,44,'#ffd13c',.62,.58,.78,.59],
  Hound:[58,43,'#51ff46',.72,.42],
  Scarab:[57,44,'#ff197c',.63,.53,.82,.54],
  Frostback:[57,36,'#9bfcff',.66,.61,.88,.62],
};
function iceCrown(p) {
  // The mineral teeth push up behind the carapace. Their bases are
  // hidden, leaving only the facets above the rim of the shell.
  for(let i=0;i<4;i++){
    const x=-19+i*10.4,y=-17;
    const dx=x-7+i*.85,top=-40-[1,5,7,3][i];
    ctx.beginPath();ctx.moveTo(x-6,y);
    ctx.bezierCurveTo(x-5,y-9,dx+5,top+7,dx,top);
    ctx.bezierCurveTo(dx+10,top+3,x+7,y-14,x+7,y);
    ctx.fillStyle=gradient(x-4,top,x+2,y,[[0,'#e1ffff'],[.22,'#76daeb'],[.47,'#286985'],[.82,'#1d2240']]);
    ctx.fill();ctx.strokeStyle='#101934';ctx.lineWidth=1.5;ctx.stroke();
    poly([[dx+2,top+2],[x+5,top+13],[x+6,y-2],[x-3,y],[x+1,top+12]],'#234982');
    poly([[dx+1.6,top+1.7],[dx+5.9,top+7],[x-1,top+12]],'#bff7ff');
    bezier([[dx+3,top+2],[dx+9,top+6],[x+4,top+12],[x+6,y-4]],'#72abc7',.85);
    glow(dx+4,top+5,4.2,'#83ecffa0',.6+.35*Math.cos(p+i));
  }
}
function woodlandHunter(kind,p){
  ctx.save();
  ctx.imageSmoothingQuality='high';
  const shift=Math.sin(p),heave=Math.cos(2*p);
  if(kind==='Cinder'){
    // A magma slug glides on a rolling bed of embers. Keep its weight
    // low and the silhouette at the same floor as the walking creatures.
    for(let i=0;i<5;i++){
      const x=11+i*10+2*Math.cos(p+i);
      ellipse(x,57,7,5+.6*Math.sin(p+i),'#281425');
      ellipse(x,58,4.5,2,'#bb3519');
    }
    const w=56+heave*1.7,h=49-heave*1.65;
    ctx.drawImage(parts.Cinder,32-w/2,58-h,w,h);
    ctx.globalCompositeOperation='lighter';
    glow(41,40,9,'#ff7800ae',.62+.31*shift);
    for(let i=0;i<3;i++){
      const step=((p/TAU)+i/3)%1;
      const x=12+i*11+3*Math.sin(p+i),y=18-14*step;
      glow(x,y,3,'#ff3500ce',1-step);ellipse(x,y,1-step*.8,1.8-step,'#ffbe53');
    }
    ctx.restore();return;
  }
  const [w,h,colour,...eyes]=packBodies[kind];
  const base=50.4+heave;
  const skin=kind==='Moss'?'Thornbug':kind==='Scarab'||kind==='Hound'?'Stonebug':'Beetle';
  hunterFeet(p,false,skin,base);
  ellipse(29,base-3,20,7,'#151020');
  ctx.save();ctx.translate(32+.72*shift,base);
  ctx.rotate((kind==='Hound'?.06:.035)*Math.sin(p+.32));
  if(kind==='Frostback')iceCrown(p);
  ctx.drawImage(parts[kind==='Frostback'?'Stonebug':kind],-w/2,-h,w,h);
  ctx.globalCompositeOperation='lighter';
  for(let i=0;i<eyes.length;i+=2){
    const x=(eyes[i]-.5)*w, y=(eyes[i+1]-1)*h;
    glow(x,y,kind==='Cyclops'?9:5,colour+'a0',.48+.28*shift);
  }
  ctx.restore();
  hunterFeet(p,true,skin,base);
  ctx.restore();
}

function energyCore(p) {
  ctx.save();
  const pulse=.5+.5*Math.sin(p);
  ctx.translate(32,32+1.5*Math.cos(p));
  ctx.imageSmoothingQuality='high';
  glow(0,0,28.5,'#41fce9af',.65+.32*pulse);
  ctx.drawImage(parts.Core,-25,-23.7,50,47.4);
  ctx.globalCompositeOperation='lighter';
  glow(0,0,18,'#24efeeb0',.3+.68*pulse);
  ctx.rotate(p*.25);
  const length=6+6*pulse;
  for(let i=0;i<4;i++) {
    poly([[-1.85,0],[0,-length],[1.85,0]],'#ecffffd0');
    ctx.rotate(Math.PI/2);
  }
  ctx.rotate(p*.75);
  for(let i=0;i<2;i++){
    glow(0,-25,4,'#56ffffc4');
    ellipse(0,-25,1.3,1.3,'#e1fffc');
    ctx.rotate(Math.PI);
  }
  ctx.restore();
}

// Attach appendages independently so the body remains readable on every beat.
function deepHunter(kind,p) {
  const pulse=Math.sin(p);
  ctx.save();
  ctx.imageSmoothingQuality='high';
  if(kind==='Jelly'||kind==='Aurelia') {
    const blue=kind==='Aurelia';
    // Tentacles trail the contraction of the bell with a delay at each tip.
    for(let i=-3;i<=3;i++){
      const x=32+i*5.7, phase=p-i*(blue?.87:.5);
      const tip=59-i*i*.94+2*Math.cos(phase);
      const path=[[x,27],[x+5*Math.sin(phase),38],[x+10*Math.sin(phase-1.6),45],
                  [x+6*Math.sin(phase-2.7),tip]];
      bezier(path,'#261643',4.3);
      bezier(path,gradient(0,30,0,tip,blue?[[0,'#1b103b'],[.46,'#05a6df'],[1,'#93ffff']]:[[0,'#1b103b'],[.46,'#8147b6'],[1,'#edb0ff']]),2.35);
      ellipse(...path[3],1.3,1.35,blue?'#93fffd':'#c781f0');
    }
    const w=(blue?56:51)+3*pulse,h=(blue?35:31)-1.6*pulse;
    ctx.drawImage(parts[kind],32-w/2,4+1.6*pulse,w,h);
  } else {
    ctx.translate(34,32+1.4*pulse);
    ctx.rotate(.07*Math.sin(p-.6));
    const fin=gradient(-30,-18,-16,11,kind==='Piranha'?[[0,'#ffb85a'],[.3,'#ec3228'],[1,'#561336']]:[[0,'#95c5d5'],[.28,'#22576a'],[.7,'#123b4b'],[1,'#0e162a']]);
    // The fan opens at the extremes of the stroke.
    const tip=-30+3*pulse*pulse;
    for(const d of [-1,1]){
      const ray=14*d+pulse*5;
      poly([[-8,2],[tip,ray],[tip+3,ray*.39],[tip-1,pulse*3],[-13,-3]],'#0c1628');
      poly([[-12,0],[tip+2,ray*.9],[tip+4,ray*.4],[tip+1,pulse*3]],fin);
      line(-16,0,tip+2,ray*.78,'#7096a2',1);
    }
    ctx.drawImage(parts[kind],-19,-22,46,44);
  }
  ctx.restore();
}

function briar(p,kind){
  const sway=4*Math.sin(p);
  const x=32+sway;
  const stalk=[[32,60],[29-sway,50],[34+sway,46],[x,31]];
  bezier(stalk,'#120f21',7);
  bezier(stalk,gradient(29,48,36,49,[[0,'#789353'],[.6,'#35543b'],[1,'#152828']]),4.6);
  for(const d of [-1,1]){
    const y=43+d*4;
    const edge=32+21*d, tip=y+Math.sin(p+d)*3-6;
    poly([[32,y+10],[32+6*d,y],[edge,tip],[edge-4*d,y+4],[edge-7*d,y+3],[edge-10*d,y+8]],'#122720');
    poly([[32,y+8],[32+6*d,y],[edge,tip],[edge-6*d,y+2]],'#527340');
    line(32+3*d,y+5,edge-2*d,tip+2,'#adc066',1.3);
  }
  ctx.save();
  ctx.imageSmoothingQuality='high';
  ctx.translate(x,22+1.5*Math.cos(p));
  ctx.rotate(.115*Math.sin(p));
  ctx.drawImage(parts[kind],-22,-19,44,39);
  glow(7,4,8,'#ff76007c',.66+.32*Math.sin(p));
  ctx.restore();
}

function nocturnal(kind,p) {
  const frost=kind==='Frostwing',moth=frost||kind==='Moth', beat=Math.sin(p);
  ctx.save();
  ctx.imageSmoothingQuality='high';
  ctx.translate(32+.55*Math.cos(p),32+1.6*beat);
  for(const d of [-1,1]){
    ctx.save();ctx.scale(d,1);
    ctx.translate(10,0);
    ctx.rotate(.84*beat-.24);
    for(let j=0;j<4;j++) {
      const col=frost?'#42d7de':moth?'#82609b':'#436586';
      const blade=gradient(0,0,17,-8,[[0,'#110e23'],[.69,col],[1,'#96aed6']]);
      const x=(frost?17:15)-j, y=(frost?-14:-11)+6*j;
      poly([[-4,-3],[x*.65,y-4],[x,y],[x-3,y+3],[2,9]],'#110e24');
      poly([[1,1],[x*.65,y-3],[x-1,y],[x-4,y+2],[1,8]],blade);
    }
    ctx.restore();
  }
  if(moth){
    for(const d of [-1,1]){
      line(d*7,12,d*11,19,'#21152f',3);
      line(d*11,18,d*8,22,'#bea78d',2);
    }
    ctx.drawImage(frost?parts.Cyclops:parts.Beetle,-17,-14,34,30);
  }else{
    ctx.drawImage(parts.Owl,-21,-21,42,45);
  }
  ctx.restore();
}

function sentinel(kind,p){
  ctx.save();
  ctx.imageSmoothingQuality='high';
  if(kind==='Mask'){
    ctx.translate(32,33+Math.sin(p)*1.3);
    ctx.rotate(.024*Math.cos(p));
    ctx.drawImage(parts.Mask,-30,-29,60,57);
  }else{
    // Alternating weighted footfalls under the heavy brass armour.
    for(const d of [1,-1]){
      const lift=Math.max(0,d*Math.sin(p))*6, x=32+d*(11+5*Math.cos(p));
      line(32+d*9,38,x,57-lift,'#130e1a',11);
      line(32+d*9,38,x,57-lift,'#59403c',7);
      ellipse(x+1.5,58-lift,8.5,4.5,'#1c1521');
      ellipse(x+1.5,57-lift,7,3.2,gradient(0,54-lift,0,60-lift,
              [[0,'#d4ad6d'],[.55,'#805033'],[1,'#392932']]));
    }
    ctx.translate(32+1.4*Math.cos(p),26+Math.cos(2*p));
    ctx.rotate(.047*Math.sin(p));
    ctx.drawImage(parts.Herald,-26,-22,52,47);
  }
  ctx.restore();
}
