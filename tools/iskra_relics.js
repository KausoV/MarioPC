// The art is baked offline. Leave a transparent gutter even on the brightest
// frame, since the renderer assembles each collectible from four small cells.
function glint(x,y,r,colour) {
  glow(x,y,1.7*r,colour,.85);
  poly([[x,y-r],[x+r*.21,y-r*.21],[x+r*.87,y],[x+r*.19,y+r*.18],
        [x,y+r],[x-r*.19,y+r*.18],[x-r*.87,y],[x-r*.21,y-r*.21]],'#fffbe0');
}
function relic(kind,p) {
  const pulse=.5+.5*Math.sin(p), heart=kind==='Heart', prism=kind==='Prism';
  const sprite=parts[heart||prism?kind:'Lamp'];
  ctx.save();
  ctx.imageSmoothingQuality='high';
  ctx.translate(32,32+1.25*Math.cos(p));
  if(heart) {
    // A quick double beat leaves a small rest between pulses.
    const beat=Math.pow(pulse,5)+.47*Math.pow(.5+.5*Math.sin(2*p-2.6),7);
    const w=51+4.4*beat, h=w*sprite.height/sprite.width;
    glow(0,0,28,'#ff31559f',.68+.25*beat);
    ctx.drawImage(sprite,-w/2,-h/2,w,h);
    glint(-8,-10,2+3.1*beat,'#fff8b6ca');
  } else if(prism) {
    const w=26+6*Math.cos(p);
    glow(0,0,29,'#39ffcdb2',.72+.24*pulse);
    ctx.drawImage(sprite,-w/2,-27,w,54);
    ctx.globalCompositeOperation='lighter';
    glow(1,0,15,'#47ffbfad',.3+.67*pulse);
    glint(6*Math.cos(p),-8+14*Math.sin(p),3.6,'#a8ffe1ce');
  } else {
    ctx.translate(0,-26);
    ctx.rotate(.058*Math.sin(p));
    ctx.translate(0,26);
    const h=54, w=h*sprite.width/sprite.height;
    glow(0,0,27,'#ff8336a9',.64+.35*pulse);
    ctx.drawImage(sprite,-w/2,-h/2,w,h);
    ctx.globalCompositeOperation='lighter';
    const flicker=.54+.25*Math.sin(2*p)+.19*Math.sin(3*p);
    glow(0,6,16,'#ff9810cd',flicker);
    ellipse(-1+1.7*Math.cos(p),7-flicker*2,2.1,3+6*flicker,'#ffda808b',.23*Math.sin(p));
    glint(9,-12,1.8+pulse,'#ffcea699');
  }
  ctx.restore();
}

function fireOrb(p,hostile) {
  ctx.save();
  ctx.imageSmoothingQuality='high';
  ctx.translate(32,32);
  ctx.rotate(-p);
  const r=(hostile?24:22)+1.4*Math.sin(2*p);
  glow(0,0,30,'#ff7a0bb0');
  ctx.drawImage(parts.Fire,-r,-r,r*2,r*2);
  ctx.globalCompositeOperation='lighter';
  glow(0,0,16,'#ffbf2acc',.76+.18*Math.cos(p));
  ctx.restore();
}

function fireBloom(n) {
  // The three native impact stages read phases 0, 2 and 4. An initial
  // flash opens into a corona, which breaks into individual fading sparks.
  const t=n<=4?n/4:(8-n)/4;
  ctx.save();
  ctx.translate(32,32);
  glow(0,0,30,'#ff6523c9',1-.7*t);
  for(let i=0;i<10;++i) {
    ctx.save();
    ctx.rotate(i*TAU/10+.25*t);
    const tip=12+(i%2?14:18)*Math.sqrt(t), start=tip*(.08+.74*t);
    const w=2.6+1.2*Math.sin(i*3.1+2*t);
    poly([[-w,-start],[0,-tip],[w*1.12,-start],[0,-start+3]],'#f55214');
    line(0,-start,0,-tip+1,'#ffde65',1.8);
    if(i%2===0)ellipse(4,-tip+4,1.3,1.8,'#fff6b4');
    ctx.restore();
  }
  const r=15+6*Math.sin(Math.PI*t)-10*t;
  ctx.globalAlpha=1-.67*t;
  ctx.drawImage(parts.Fire,-r,-r,2*r,2*r);
  ctx.globalCompositeOperation='lighter';
  glint(0,0,16-11*t,'#fffbc3fa');
  ctx.restore();
}

// One award across the two score cells. Both halves share the same pulse.
function extraLife(right,n) {
  ctx.save();
  ctx.translate(right?-64:0,0);
  ctx.imageSmoothingQuality='high';
  const r=26+2.5*Math.sin(n*TAU/8);
  glow(32,32,30,'#ff3e668a');
  ctx.drawImage(parts.Heart,32-r,32-.82*r,2*r,1.64*r);
  ctx.textAlign='center';ctx.textBaseline='middle';
  ctx.font='bold 54px "Segoe UI"';
  ctx.strokeStyle='#401932';ctx.lineJoin='round';ctx.lineWidth=7;
  ctx.strokeText('+1',92,29,65);
  ctx.fillStyle='#fff4c6';ctx.fillText('+1',92,29,65);
  ctx.restore();
}
