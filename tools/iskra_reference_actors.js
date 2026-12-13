// Drawing routines from the supplied Iskra artwork.
function makeCanvas(w,h){const c=document.createElement('canvas');c.width=w;c.height=h;return c;}
function sprite(w,h,fn){const c=makeCanvas(w,h);fn(c.getContext('2d'),w,h);return c;}
function round(x,y,w,h,r,fill,stroke){ctx.beginPath();ctx.roundRect(x,y,w,h,r);if(fill){ctx.fillStyle=fill;ctx.fill();}if(stroke){ctx.strokeStyle=stroke;ctx.stroke();}}
function ellipse(x,y,rx,ry,fill,rot=0){ctx.beginPath();ctx.ellipse(x,y,rx,ry,rot,0,TAU);ctx.fillStyle=fill;ctx.fill();}
function line(x1,y1,x2,y2,color,width=1){ctx.beginPath();ctx.moveTo(x1,y1);ctx.lineTo(x2,y2);ctx.strokeStyle=color;ctx.lineWidth=width;ctx.lineCap='round';ctx.stroke();}
// Reuse soft halos. No new screen-sized blur surfaces per spark per frame.
const haloSprites=new Map();
function glow(x,y,r,color,alpha=1){
 if(r<=0||alpha<=0)return;
 let halo=haloSprites.get(color);
 if(!halo){
  halo=sprite(128,128,(g)=>{const gr=g.createRadialGradient(64,64,0,64,64,64);
   gr.addColorStop(0,color);gr.addColorStop(1,color.slice(0,7)+'00');
   g.fillStyle=gr;g.fillRect(0,0,128,128);});
  haloSprites.set(color,halo);
 }
 ctx.save();ctx.globalAlpha*=clamp(alpha);ctx.drawImage(halo,x-r,y-r,r*2,r*2);ctx.restore();
}
function poly(points,fill){ctx.beginPath();points.forEach((p,i)=>i?ctx.lineTo(...p):ctx.moveTo(...p));ctx.closePath();ctx.fillStyle=fill;ctx.fill();}
function bezier(points,color,width=1){ctx.beginPath();ctx.moveTo(...points[0]);for(let i=1;i<points.length;i+=3)ctx.bezierCurveTo(...points[i],...points[i+1],...points[i+2]);ctx.strokeStyle=color;ctx.lineWidth=width;ctx.lineCap='round';ctx.stroke();}
function gradient(x,y,x2,y2,stops){const g=ctx.createLinearGradient(x,y,x2,y2);stops.forEach(s=>g.addColorStop(...s));return g;}
function spark(x,y,r,alpha=1,i=0,light=true){
 const pulse=.84+.16*Math.sin(clock*3+i);ctx.save();ctx.globalAlpha=alpha;
 glow(x,y,Math.min(28,r*4.6),'#ffc15d65',pulse);
 ctx.save();ctx.translate(x,y);ctx.rotate(Math.sin(clock*1.8+i)*.13);
 poly([[0,-r*1.36],[r*.34,-r*.32],[r,0],[r*.31,r*.26],[0,r*1.32],[-r*.3,r*.3],[-r,0],[-r*.33,-r*.29]],'#f8cb79');
 poly([[0,-r*1.36],[r*.34,-r*.32],[0,0],[-r,0]],'#fff4c5');
 poly([[0,0],[r,0],[r*.31,r*.26],[0,r*1.32]],'#ec9f53');
 ellipse(0,0,r*.21,r*.23,'#fff8df');ctx.restore();ctx.restore();if(light)addLight(x,y,41,.47);
}
function drawEnemy(e){if(e.dead)return;const x=e.x-cam,y=e.y;if(x<-80||x>W+80)return;ctx.save();ctx.translate(x+e.w/2,y+e.h/2);
 if(e.type==='beetle'){
  for(const far of [true,false])for(let j=0;j<3;j++){
    const a=gaitAngle+(j+(far?1:0))*Math.PI, lift=Math.max(0,-Math.sin(a));
    const hx=-14+j*13,kx=hx+Math.cos(a-.6)*3+(j-1)*2,tx=hx+Math.cos(a)*6+(j-1)*3;
    const ky=13-lift*4,ty=(far?16:19)-lift*6, tone=far?'#55566b':'#c0afbc';
    line(hx,6,kx,ky,tone,2.25);line(kx,ky,tx,ty,tone,2.15);line(tx,ty,tx+2,ty,tone,1.8);
  }
  ctx.translate(0,-Math.abs(Math.sin(gaitAngle))*1.15);ellipse(0,1,24,16,'#202437');ellipse(0,-1,22,15,gradient(-20,-14,20,12,[[0,'#d3b5db'],[.43,'#9b77ae'],[.72,'#775988'],[1,'#453954']]));
  bezier([[-20,-6],[-18,-12],[-8,-15],[-2,-14]],'#e4cad9',1.5);
  bezier([[0,-13],[-1,-7],[-2,-4],[-1,-2]],'#6f3e69',1.5);
  for(const d of [-1,1]){
    bezier([[d*2,-4],[d*7,-3],[d*12,-8],[d*17,-6]],'#bea0c7',1.6);
    ellipse(d*15,-1,2.9,2.2,'#6d4877');
    ellipse(d*8,-9,1.6,1.9,'#f1c29c');
  }
  for(const side of [-1,1]){ellipse(side*8,4,4,5,'#233544');ellipse(side*8,5,2,3,'#f6ce88');glow(side*8,5,7,'#f6ce8844');}
  const aw=Math.sin(gaitAngle)*2;line(-12,-12,-16,-22+aw,'#b0b2a0',1.5);line(12,-12,16,-22-aw,'#b0b2a0',1.5);ellipse(-16,-22+aw,2,2,'#dbc79a');ellipse(16,-22-aw,2,2,'#dbc79a');}
 else{const flap=Math.sin(gaitAngle);

  for(const side of [-1,1]){ctx.save();ctx.scale(1,1);
   ellipse(side*16,-6,19,8*(.6+.4*Math.abs(flap)),'#aea7cecc',side*(-.4-flap*.5));
   ellipse(side*13,4,13,6*(.6+.4*Math.abs(flap)),'#8f88b8cc',side*(.3+flap*.4));
   ellipse(side*17,-7,5,2.2,'#fbddf0b8',side*-.4);
   ellipse(side*22,-8-flap*2,3.4,2.5,'#766181',side*(-.4-flap*.5));
   ellipse(side*22,-8-flap*2,1.65,1.4,'#ffd7a3');ctx.restore();}
  ellipse(0,0,9,16,'#666589');ellipse(0,9,6,7,'#c9bbce');
  for(const side of [-1,1]){ellipse(side*4,-5,2,3,'#ffe2a4');glow(side*4,-5,6,'#ffe2a455');}
  line(-3,-14,-7,-20,'#b0aac6',1);line(3,-14,7,-20,'#b0aac6',1);}
 ctx.restore();}
