// Offline canvas art for the creatures and relics living in Iskra's forest.
// Each drawing uses a 64-unit square. The runtime slices the baked poses along
// the same sprite cells used by the native movement and occlusion code.
const TAU = Math.PI*2, W = 128, cam = 0;
const clamp = x => Math.max(0, Math.min(1, x));
const lerp = (a,b,t) => a+(b-a)*t;
let clock=0, gaitAngle=0, ctx;
const flameAnchors=[];
const animations = ['Idle','Walk','Run','Jump','Fall','Swim','Climb','Crouch','Cast','Brake','Sleep',
  'Beetle','Moth','Stonebug','Thornbug','Roll','Herald','Jelly','Minnow','Thistle','Ember','Owl','Mask','Bark',
  'Core','Heart','Prism','Lamp','Wisp','Flare','Bubble','Fern','Beacon','Spring','Bough','Shard','Petal','Amber','Warden','10','20','40','50','80','0','00','+','1',
  'Moss','Cyclops','Toadstool','Hound','Cinder','Scarab','Frostback','Frostwing','Orchid','Piranha','Aurelia'];
const FRAMES=8, TILE=96;
const jade='#71b5a3',gold='#ffe7a1',ink='#19323c',lilac='#bdafda';
function gem(x,y,w,h,tone){
  poly([[x,y-h],[x+w,y-1],[x+1,y+h],[x-w,y+1]],tone);
  poly([[x,y-h],[x+1,y],[x-w,y+1]],'#e2fff042');line(x-w,y+1,x,y-h,'#dcece0aa',.9);
}
function stem(x,y,lean){bezier([[x,y],[x-3,y-13],[x+6,y-23],[x+lean,y-33]],'#527e74',3);
  for(let i=1;i<=3;i++){const v=i%2===0?1:-1;ellipse(x+v*5,y-i*7,7,2.8,'#91b998',v*-.52);}}
function eye(x,y,s=1){ellipse(x,y,4.3*s,5*s,ink);ellipse(x+.4*s,y,2.3*s,3*s,gold);ellipse(x,y-1.4*s,.9*s,1*s,'#fffae4');}
function legs(p,tone){
  // Alternating tripod gait: one tripod plants as the other reaches forward.
  for(const far of [true,false]){
    for(let i=0;i<3;i++){
      const a=p+i*Math.PI+(far?Math.PI:0);
      const x=17+i*14+(far?1:-2), lift=Math.max(0,-Math.sin(a));
      const toeX=x+Math.cos(a)*7+(i-1)*4;
      const toeY=(far?53:57)-lift*8;
      const kneeX=x+(i-1)*3+Math.cos(a-.4)*3;
      const kneeY=48-lift*5;
      line(x,40,kneeX,kneeY,far?'#39505a':tone,3);
      line(kneeX,kneeY,toeX,toeY,far?'#50606d':tone,2.8);
      line(toeX,toeY,toeX+3,toeY,far?'#50606d':'#c8c3b4',2);
    }
  }
}
function painted(kind,n){
 const p=n/FRAMES*TAU, s=Math.sin(p);
 if(kind==='+'||kind==='1'){extraLife(kind==='1',n);return;}
 const label = ['10','20','40','50','80','0','00'].includes(kind);
 if(label){ctx.textAlign='center';ctx.textBaseline='middle';ctx.font='bold 52px Georgia';
   ctx.strokeStyle='#393448';ctx.lineWidth=3;ctx.strokeText(kind,32,34,63);
   ctx.fillStyle='#ffe4ac';ctx.fillText(kind,32,34,63);return;}
 if(packBodies[kind]||kind==='Cinder'){woodlandHunter(kind,p);return;}
 if(kind==='Moth'||kind==='Frostwing'||kind==='Owl'){nocturnal(kind,p);return;}
 if(['Jelly','Minnow','Piranha','Aurelia'].includes(kind)){deepHunter(kind,p);return;}
 if(kind==='Thistle'||kind==='Orchid'){briar(p,kind);return;}
 if(kind==='Mask'||kind==='Herald'){sentinel(kind,p);return;}
 if(['Beetle','Stonebug','Thornbug','Roll'].includes(kind)){hunter(kind,p);return;}
 if(kind==='Warden'){
   legs(p,'#658577');round(12,15,40,36,11,gradient(0,10,46,54,[[0,'#adb3a0'],[1,'#465867']]),ink);
   for(const side of [-1,1]){const x=32+side*14;bezier([[x,19],[x+side*7,13],[x+side*4,8],[x+side*10,3]],'#8ea68e',3);
     line(x+side*7,11,x+side*13,10,'#b4bb97',2);}
   ellipse(32,31,18,10,'#263f47');eye(24,30,.9);eye(39,30,.9);gem(32,44,4,6,jade);
   return;
 }
 if(kind==='Bark'){
   legs(p,'#637876');ellipse(32,31,30,20,'#3f5361');
   for(let i=0;i<4;i++)gem(6+i*14,29+(i%2)*3,10,14,i%2?'#738581':'#9caa96');
   return;
 }
 if(kind==='Core'){energyCore(p);return;}
 if(['Heart','Prism','Lamp','Beacon'].includes(kind)){relic(kind,p);return;}
 if(kind==='Amber'){spark(32,32+s*1.4,14,.98,n,false);return;}
 if(kind==='Spring'){for(let i=0;i<3;i++)bezier([[7,48-i*10],[18,32-i*8],[41,57-i*10],[57,34-i*10]],'#97b7a1',3.8);
   round(2,6,60,9,4,'#c5ccbd');round(4,51,56,8,4,'#6a9188');return;}
 if(kind==='Bough'){round(0,6,64,46,3,gradient(0,7,0,52,[[0,'#b4b499'],[.19,'#789477'],[.32,'#465865'],[1,'#263845']]));
   for(let i=0;i<4;i++){const x=i*16;bezier([[x,28],[x+7,24],[x+9,36],[x+16,33]],'#77928b',2);}
   line(0,10,64,10,'#d2cfab',3);return;}
 if(kind==='Fern'){stem(31,64,0);stem(35,35,1);return;}
 if(kind==='Bubble'){ellipse(32,32,23,23,'#afc6e32d');ctx.beginPath();ctx.arc(32,32,22,2.8,5.4);ctx.strokeStyle='#b9e8e3';ctx.lineWidth=2.8;ctx.stroke();ellipse(24,20,5,3,'#e7f1ec');return;}
 if(kind==='Shard'){ctx.translate(32,32);ctx.rotate(p);gem(0,0,13,25,'#979189');gem(6,-4,5,9,'#c8cba2');return;}
 if(kind==='Petal'){ctx.translate(32,32);ctx.rotate(p);ellipse(0,0,12,24,lilac,.3);line(-4,16,4,-16,'#daf1d9',2);return;}
 if(kind==='Wisp'||kind==='Ember'){fireOrb(p,kind==='Ember');return;}
 if(kind==='Flare'){fireBloom(n);return;}
}
const heroCount=11;
function packPreview(atlas) {
  const tiles=['Hound','Cyclops','Toadstool','Moss','Beetle','Cinder',
               'Stonebug','Scarab','Thornbug','Frostback','Moth','Frostwing',
               'Thistle','Orchid','Minnow','Piranha','Jelly','Aurelia'];
  const page=makeCanvas(6*132,3*128),draw=page.getContext('2d');
  const sky=draw.createLinearGradient(0,0,0,page.height);
  sky.addColorStop(0,'#1c2035');sky.addColorStop(.5,'#4e4b66');sky.addColorStop(1,'#19233b');
  draw.fillStyle=sky;draw.fillRect(0,0,page.width,page.height);
  tiles.forEach((name,i)=>{
    const x=i%6*132+18,y=Math.floor(i/6)*128+16;
    draw.drawImage(atlas,TILE,animations.indexOf(name)*TILE,TILE,TILE,x,y,TILE,TILE);
  });
  return page;
}

function bakeAtlas(){
  const heroTop=animations.length*TILE;
  const atlas=makeCanvas(FRAMES*TILE,heroTop+heroCount*(64+128)),sheet=atlas.getContext('2d');
  for(let row=heroCount;row<animations.length;++row){
    ctx=sheet;
    for(let n=0;n<FRAMES;n++){
      gaitAngle=n/FRAMES*TAU;clock=n*.091+row*.127;ctx.save();ctx.translate(n*TILE,row*TILE);
      ctx.beginPath();ctx.rect(0,0,TILE,TILE);ctx.clip();ctx.scale(TILE/64,TILE/64);
      painted(animations[row],n);ctx.restore();
    }
  }
  sheet.imageSmoothingQuality='high';
  bakeGuardian(sheet,heroTop);
  const preview=makeCanvas(8*TILE,Math.ceil(animations.length/8)*TILE);
  const grid=preview.getContext('2d');
  grid.fillStyle='#343349';grid.fillRect(0,0,preview.width,preview.height);
  animations.forEach((kind,row)=>{
    const hero=row<heroCount,side=hero?64:TILE;
    grid.drawImage(atlas,side,hero?heroTop+row*side:row*TILE,side,side,
                   row%8*TILE,Math.floor(row/8)*TILE,TILE,TILE);
  });
  const png=c=>c.toDataURL('image/png').split(',')[1];
  return [png(atlas),flameAnchors,png(preview),png(guardianStudy(64)),png(guardianStudy(128)),
          png(guardianGallery()),png(packPreview(atlas))];
}
