// Offline articulated artwork, in the same 4x pixels used for the game world.
// The head, boots, armour and lantern remain rigid. Shoulder and hip sockets
// follow the body, while each foot has an independent ground contact.
const guardian = {};
async function loadGuardian(data) {
  const img = new Image();
  img.src = 'data:image/png;base64,' + data;
  await img.decode();
  // Bounding rectangles of the four isolated paintings, including the outline.
  const cuts = {head:[73,153,511,331],coat:[713,85,438,470],
                boot:[92,754,471,384],lamp:[756,649,364,544]};
  if (img.width!==1254 || img.height!==1254) throw Error('Unexpected guardian sheet');
  for(const [key,rect] of Object.entries(cuts)) {
    const [, ,w,h]=rect, canvas=makeCanvas(w,h);
    canvas.getContext('2d').drawImage(img,...rect,0,0,w,h);
    guardian[key]=canvas;
  }
}
function hinge(x,y,r,lit) {
  ellipse(x,y,r,r,'#170f25');
  ellipse(x,y,r*.79,r*.78,lit?'#d18b3b':'#675274');
  ellipse(x-.18*r,y+.07*r,r*.59,r*.59,'#302840');
  ellipse(x+.06*r,y-.16*r,.35*r,.36*r,lit?'#faca80':'#a6a6ba');
  line(x-r*.16,y-.06*r,x+r*.23,y-.24*r,'#281b38',.78);
  ellipse(x-.23*r,y-.66*r,.25*r,.09*r,'#fff1c5',-.32);
}
function link(x,y,tx,ty,w,lit) {
  const len=Math.hypot(tx-x,ty-y);
  ctx.save();ctx.translate(x,y);ctx.rotate(Math.atan2(ty-y,tx-x));
  line(0,0,len,0,'#1c152d',w);
  line(0,0,len,0,lit?'#755028':'#433850',.67*w);
  const c=gradient(0,-w*.49,0,w*.5,lit?
    [[0,'#593528'],[.22,'#eca951'],[.38,'#fff6b8'],[.7,'#b78353'],[1,'#482331']]:
    [[0,'#332940'],[.32,'#767db0'],[.47,'#c6c2d4'],[.63,'#7c7290'],[1,'#261934']]);
  round(len*.14,-w*.44,len*.61,w*.88,w*.19,c);
  if(len>w*1.25){
    for(const t of [.29,.68]){
      line(len*t,-w*.38,len*t,w*.38,'#331e29',1.45);
      line(len*t-.5,-w*.34,len*t-.5,w*.34,lit?'#ffcd72':'#d7a364',.76);
    }
    line(len*.35,-w*.105,len*.57,-w*.105,'#fff7cd88',.55);
  }
  ctx.restore();
}
function arm(sx,sy,ex,ey,hx,hy,w,lit) {
  link(sx,sy,ex,ey,w,lit);
  link(ex,ey,hx,hy,1.08*w,lit);
  hinge(ex,ey,.57*w,lit);
}
function glove(x,y,r,lit) {
  ellipse(x,y,r*1.14,r,'#160e22');
  ellipse(x,y-.22*r,.94*r,.74*r,lit?'#976349':'#655978');
  for(let i=-1;i<=1;i++) {
    const fx=x+i*r*.56,fy=y+.12*r-Math.abs(i)*.1*r;
    ellipse(fx,fy,.34*r,.58*r,'#281629');
    ellipse(fx,fy,.24*r,.46*r,lit?'#edb573':'#8c869d');
    ellipse(fx+.05*r,fy-.28*r,.18*r,.15*r,lit?'#ffecb9':'#d5c9ab');
  }
}
function glass(x,y,h,angle,phase,cast) {
  // The ring, not the centre of the cage, is attached to the fingers.
  ctx.save();ctx.translate(x,y);ctx.rotate(angle);
  const w=h*.67;
  ctx.drawImage(guardian.lamp,-w*.5,-h*.042,w,h);
  const cy=h*.555, flame=ctx.getTransform().transformPoint({x:0,y:cy});
  ctx.globalCompositeOperation='lighter';
  const intensity=.49+.18*Math.sin(phase*3)+.15*Math.cos(phase*2);
  glow(0,cy,h*.235,'#ffb630c0',intensity+cast*.4);
  ellipse(-.016*w,cy-.025*h,.085*w,h*(.04+intensity*.058),'#fff4a287',.15*Math.sin(phase*2));
  ellipse(-.21*w,cy-.07*h,.032*w,.071*h,'#fff0b396',.19);
  ctx.restore();
  return flame;
}
function ribbon(x,y,length,lift,phase,scale) {
  // Two overlapping ends. Only their trailing edges respond to the wind.
  ctx.save();ctx.translate(x,y);ctx.scale(length/22,scale);ctx.lineJoin='round';
  const a=lift+2.35*Math.sin(phase), b=lift*.43+1.6*Math.cos(phase);
  ctx.beginPath();ctx.moveTo(0,0);ctx.bezierCurveTo(-9,2,-10,b+8,-21,a+5);
  ctx.lineTo(-17,a+8);ctx.lineTo(-20,a+11);ctx.bezierCurveTo(-11,b+12,-8,7,0,5);
  ctx.fillStyle='#542275';ctx.strokeStyle='#2e163c';ctx.lineWidth=1.6;ctx.stroke();ctx.fill();
  ctx.beginPath();ctx.moveTo(0,-2);ctx.bezierCurveTo(-9,1,-11,b+5,-22,a-1);
  ctx.lineTo(-20,a+3);ctx.lineTo(-23,a+5);ctx.bezierCurveTo(-12,b+10,-7,4,0,4);
  ctx.fillStyle=gradient(-18,1,0,1,[[0,'#8e39c1'],[.47,'#db7eef'],[1,'#641f89']]);
  ctx.strokeStyle='#341647';ctx.lineWidth=1.6;ctx.stroke();ctx.fill();
  bezier([[-2,-1],[-9,1],[-13,b+5],[-21,a]],'#ffbcf2',1);
  ctx.restore();
}
function helmet(x,y,w,h,tilt,phase,antenna,asleep) {
  ctx.save();ctx.translate(x,y);ctx.rotate(tilt);
  const ax=-w*.12, ay=-h*.45;
  const tipX=ax-3+2*Math.cos(phase),tipY=Math.max(3.35-y+Math.abs(tilt)*9,ay-antenna+.7*Math.sin(phase));
  const stem=[[ax,ay],[ax-1,ay-antenna*.6],[tipX-3,tipY+1],[tipX,tipY]];
  bezier(stem,'#251935',2);bezier(stem,'#e89d52',.8);
  glow(tipX,tipY,4.2,'#ffb84990');
  ellipse(tipX,tipY,1.9,1.9,'#944730');
  ellipse(tipX,tipY-.3,1.4,1.4,'#ffdf67');
  ellipse(tipX+.3,tipY-.7,.7,.7,'#fffaca');
  ctx.drawImage(guardian.head,-w/2,-h/2,w,h);
  for(const u of [.105,.325]){
    const ex=u*w, ey=u<.2?-.022*h:-.042*h;
    if(asleep){
      // Eyelids close for the shutdown pose.
      ellipse(ex,ey,w*.076,h*.19,'#091721',-.17);
      line(ex-1.6,ey+.5,ex+1.6,ey+.3,'#83dec7',1.25);
    }else{
      glow(ex,ey,h*.23,'#1dffe954',.72+.13*Math.cos(phase));
      ellipse(ex-.3,ey-h*.07,w*.023,h*.039,'#edffff');
    }
  }
  ctx.restore();
}

// Separate proportions for the compact guardian, the transition and the tall
// guardian. Widening the visor and shortening the stride keeps the small form
// legible without scaling one complete character to unrelated aspect ratios.
function guardianPose(kind,n,h) {
  const size=(h-64)/64, mix=(a,b)=>a+(b-a)*size;
  const phase=n*TAU/FRAMES, cos=Math.cos(phase), sin=Math.sin(phase), progress=n/(FRAMES-1);
  const run=kind==='Run', travel=run||kind==='Walk', swim=kind==='Swim', climb=kind==='Climb';
  const jump=kind==='Jump', fall=kind==='Fall', crouch=kind==='Crouch', sleep=kind==='Sleep';
  const brake=kind==='Brake', cast=kind==='Cast'?Math.cos(progress*Math.PI*.5):0;
  const tuck=jump?progress:fall?1-progress:0;
  const w=mix(34.5,42), headH=mix(22.8,31.5), coatW=mix(23,34.4), coatH=mix(21.3,36);
  const shoe=mix(11.8,16), strut=mix(4.6,7.2);
  const bob=travel?(Math.cos(phase*2)-.7)*(run?1.18:.85):
            climb?sin*1.1:swim?1.4*sin:sleep?.6*cos:.69*sin;
  const cx=26.5+(brake?-2:0)-cast*mix(2.4,4.2);
  const floor=h-2.2;
  const lean=run?2.45:travel?1.25:brake?-2:swim?3.4:jump?1.5:cast?-.7:sleep?-3:0;
  const bend=crouch?mix(5,14):sleep?mix(4,12):brake?mix(2.5,6):swim?mix(2,7):0;
  const base=mix(48,84)+bob+bend;
  const neck=base-coatH+2;
  const headY=neck-headH/2+2.25;
  const gait=travel?cos:climb?cos*.85:swim?sin*.88:0;
  const hip=base-2, footY=floor-shoe*.59;
  function leg(side){
    const far=side>0;
    const dx=side*mix(4.1,6.4);
    let ankleX=cx+dx,ankleY=footY,angle=0;
    if(travel) {
      const t=(n/FRAMES+(far?0:.5))%1;
      const planted=t<.5, u=(2*t)%1;
      const lift=planted?0:Math.sin(u*Math.PI);
      const travelX=planted?1-u*2:-Math.cos(u*Math.PI);
      ankleX=cx+side*1.2+travelX*(run?mix(12,15.2):mix(9,12.7));
      ankleY-=lift*(run?mix(6.6,15):mix(5,10));
      angle=planted?-.14+.28*u:.48*Math.cos(u*Math.PI);
    }else if(jump||fall) {
      ankleX+=far?mix(4,6)+tuck*3:-mix(5,8)-tuck*2;
      ankleY-=far?2+tuck*mix(5,16):3+tuck*mix(2,5);
      angle=far?-.2-tuck*.18:.27+tuck*.11;
    }else if(swim||climb){
      ankleX+=side*gait*5-(swim?4:0);
      ankleY-=mix(4,9)*(1+side*gait);
      angle=swim?.35+gait*.29:side*gait*.28;
    }else if(brake||crouch||sleep) {
      ankleX+=side*(brake?7:3.3)+(brake?2:0);
      angle=brake&&far?-.18:.03;
    }
    // A raised heel rotates about the toe at push-off. Keep the sole
    // above the contact line while the ankle moves through its arc.
    ankleY=Math.min(ankleY,floor-shoe*(.59*Math.cos(angle)+
                         (angle>0?.65:-.35)*Math.sin(angle)));
    const kneeX=(cx+dx+ankleX)/2+mix(1.6,3.8)+(footY-ankleY)*.45+bend*.34;
    const kneeY=(hip+ankleY)/2-(footY-ankleY)*.22;
    arm(cx+dx,hip,kneeX,kneeY,ankleX,ankleY,strut,!far);
    ctx.save();ctx.translate(ankleX,ankleY);ctx.rotate(angle);
    ctx.drawImage(guardian.boot,-shoe*.35,-shoe*.21,shoe,shoe*.8);
    ctx.restore();
  }
  leg(1);leg(-1);
  const ribbonLift=travel?(run?-4:-1):swim?-3:fall?-6:jump?3:2;
  ribbon(cx+lean-7,neck+1,brake||sleep?11:travel?15:14-4*cast,ribbonLift,phase,mix(.68,1));
  const shoulderY=neck+coatH*.34;
  // Far arm carries the light. The free arm counterbalances the front leg.
  const length=mix(22.5,32.7);
  // At launch the projectile centre is 8 native pixels below the top
  // of the tall form, i.e. 32 artwork pixels including the brass handle.
  const gripY=Math.min(floor-length,base-mix(8,7)+gait*mix(2,4)
        -cast*mix(19,63)-tuck*mix(5,14)-(climb?mix(8,21)*(1+cos):0)
        -(swim?mix(5,13):0)-(brake?mix(4,7):0));
  const pendulum=travel?(run?.177:.138)*Math.sin(phase-.9):
                 jump?.14*tuck:fall?-.09*tuck:swim?.11*cos:cast?-.1*cast:.048*Math.sin(phase-.6);
  const gripX=Math.min(62-length*(.334+Math.max(0,-Math.sin(pendulum))*.74),
                       mix(51,50)+gait*1.9+cast*1.2+(swim?cos:0));
  const sx=cx+lean+coatW*.35;
  const elbowX=(sx+gripX)/2+cast*mix(5,3);
  const elbowY=(shoulderY+gripY)/2+mix(2.6,5.4)+cast*mix(1,5);
  arm(sx,shoulderY,elbowX,elbowY,gripX,gripY,strut*.88,true);
  ctx.save();ctx.translate(cx,base);ctx.rotate(lean/coatH);
  ctx.drawImage(guardian.coat,-coatW/2,-coatH,coatW,coatH);
  glow(coatW*.214,-coatH*.53,4.2,'#44fffba0',.63+.22*sin);
  ctx.restore();
  const freeX=Math.max(mix(5,6.4),cx-coatW*.45+gait*(run?9:5.7)+(climb?1:0)-(brake?4:0));
  const freeY=base+(travel?1:0)-Math.max(0,gait)*mix(4,8)
      -(climb?mix(8,18)*(1-cos):0)-(swim?mix(4,10)+cos*6:0)-tuck*mix(2,5);
  arm(cx+lean-coatW*.37,shoulderY,Math.max(5.5,cx-coatW*.56-1.6+gait*1.8),
      (shoulderY+freeY)/2,freeX,freeY,strut,false);
  glove(freeX,freeY,mix(3.35,4.4),false);
  const tilt=travel?.038*cos+(run?.07:.025):sleep?-.22:brake?-.12:
             swim?.16:cast?-.08*cast:jump?-.09*(1-progress):fall?.12*progress:.027*sin;
  helmet(cx+lean,headY,w,headH,tilt,phase,mix(6.8,13),sleep);
  const wick=glass(gripX,gripY,length,pendulum,phase,cast);
  glove(gripX,gripY-.5,mix(2.65,3.8),true);
  return wick;
}

// Render at 4x density offline, then prefilter to the exact runtime size.
// One wick position is recorded after the lamp has rotated around its ring.
function bakeGuardian(sheet,extraTop) {
  const scale=4;
  for(const height of [64,96,128]) {
    // The middle form occupies the old square hero rows. This preserves
    // subpixel placement of the other illustrations on their original rows.
    let top=height===96?0:extraTop+(height===128?heroCount*64:0);
    const page=makeCanvas(64*scale,height*scale);
    ctx=page.getContext('2d');ctx.imageSmoothingQuality='high';
    ctx.scale(scale,scale);
    for(let row=0;row<heroCount;row++) {
      for(let f=0;f<FRAMES;f++) {
        ctx.clearRect(0,0,64,height);ctx.save();
        const wick=guardianPose(animations[row],f,height);
        ctx.restore();
        flameAnchors.push([Math.floor(wick.x/scale),Math.floor(wick.y/scale)]);
        sheet.drawImage(page,64*f,top,64,height);
      }
      top+=height;
    }
  }
}

function guardianStudy(h) {
  const c=makeCanvas(72*FRAMES,(h+8)*heroCount);
  ctx=c.getContext('2d');
  for(let i=0;i<heroCount;i++)for(let n=0;n<FRAMES;n++) {
    ctx.save();ctx.translate(n*72,i*(h+8));
    ctx.fillStyle=(n+i)%2?'#383654':'#312f49';ctx.fillRect(0,0,72,h+8);
    ctx.translate(4,4);
    guardianPose(animations[i],n,h);ctx.restore();
  }
  return c;
}
function guardianGallery() {
  const c=makeCanvas(1120,480);
  ctx=c.getContext('2d');ctx.imageSmoothingQuality='high';
  ctx.fillStyle=gradient(0,0,0,480,[[0,'#141628'],[.6,'#35415a'],[1,'#192030']]);
  ctx.fillRect(0,0,c.width,c.height);
  for(const [x,kind,n,h] of [[40,'Idle',1,64],[310,'Walk',0,128],[575,'Jump',7,128],[840,'Cast',0,128]]){
    ctx.save();ctx.translate(x,440-h*3);ctx.scale(3,3);
    ellipse(29,h,28,2.1,'#0e122199');
    const wick=guardianPose(kind,n,h);
    ctx.restore();ctx.save();
    ctx.globalCompositeOperation='lighter';glow(wick.x,wick.y,95,'#ff912a50');ctx.restore();
  }
  return c;
}
