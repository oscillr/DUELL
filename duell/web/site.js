// SPDX-License-Identifier: GPL-3.0-only
(()=>{
const TAU=Math.PI*2,still=matchMedia('(prefers-reduced-motion:reduce)').matches,L=document.body.dataset.lines.split(';');
const LN=[[330,62,2450,.050,.2,.34,1],[352,74,2300,-.043,2.4,.44,0],[388,80,2150,.047,3.6,.60,0],[446,66,2050,-.052,4.7,.62,1],[520,78,2500,.040,1.3,.30,0],[618,70,2350,-.046,.9,.42,0],[690,64,2100,.054,2.1,.50,1],[735,76,2200,-.039,5.4,.60,0],[764,72,2550,.044,3.9,.28,1],[560,92,2700,.035,5.9,.26,0]];
const size=c=>{const r=Math.min(devicePixelRatio||1,2),w=c.clientWidth,h=c.clientHeight;if(c.width!=Math.round(w*r)||c.height!=Math.round(h*r)){c.width=w*r;c.height=h*r}const x=c.getContext('2d');x.setTransform(r,0,0,r,0,0);x.clearRect(0,0,w,h);return[x,w,h]};
function waves(c,t){const[x,w,h]=size(c),W=Math.max(w,1100),k=W/1920;x.lineWidth=1.5;
 for(const[y0,am,wl,sp,ph,st,q]of LN){const f=TAU/wl,g=x.createLinearGradient(0,0,w,0);for(let i=0;i<=8;i++)g.addColorStop(i/8,`rgba(${L[q]},${st*(.72+.28*Math.sin((f*i*240+ph+TAU*sp*t)*.6+ph))})`);
  x.beginPath();for(let X=0;X<=w+12;X+=8){const p=f*X/k+ph+TAU*sp*t,y=h*(y0-140)/800+k*(am*Math.sin(p)+.22*am*Math.sin(1.7*p+ph+t*.13));X?x.lineTo(X,y):x.moveTo(X,y)}x.strokeStyle=g;x.stroke()}}
const EL=[[400,150,0,0,3.2,1],[320,118,-8,1,2.4,.8],[250,92,6,0,2,.65],[170,64,-8,1,1.8,.5],[90,34,0,0,1.8,.5]],DT=[[0,.105,3.6,11,0],[0,.105,.45,11,1],[1,-.16,4.25,8,1],[2,.21,.75,8,0]],OC=['#ff6a1a','#ff9a1f'];
const ept=(i,th,t)=>{const[a,b,r]=EL[i],R=(r+6*Math.sin(t*.42+i*1.3))*Math.PI/180,X=a*Math.cos(th),Y=b*(1+.13*Math.sin(t*.33+i))*Math.sin(th);return[X*Math.cos(R)-Y*Math.sin(R),X*Math.sin(R)+Y*Math.cos(R)]};
function rings(c,t){const[x,w,h]=size(c),s=w/850;x.translate(w/2,h/2);x.scale(s,s);
 EL.forEach(([,,,q,lw,o],i)=>{x.beginPath();for(let k=0;k<=120;k++){const p=ept(i,k/120*TAU,t);k?x.lineTo(...p):x.moveTo(...p)}x.strokeStyle=OC[q];x.lineWidth=lw;x.globalAlpha=o*.95;x.stroke()});
 DT.forEach(([i,v,p0,r,q])=>{const th=p0+t*v*TAU;for(let k=26;k>=0;k--){const p=ept(i,th-Math.sign(v)*k*.022,t);x.globalAlpha=k?.3*(1-k/26):1;x.fillStyle=OC[q];x.beginPath();x.arc(...p,k?r*(1-k/30)*.8:r*1.1,0,TAU);x.fill()}})}
function mode(c,t){const[x,w,h]=size(c),m=c.dataset.mode,P=['220,56,255','255,28,139'];x.lineWidth=2;
 if(m=='duel'){x.fillStyle='rgba(255,255,255,.22)';x.fillRect(w/2-1,h*.18,2,h*.64)}
 P.forEach((q,p)=>{for(let j=0;j<4;j++){const g=x.createLinearGradient(0,0,w,0),a=.95-j*.2;
  if(m=='stereo'){g.addColorStop(0,`rgba(${q},${p?a*.12:a})`);g.addColorStop(1,`rgba(${q},${p?a:a*.12})`)}else g.addColorStop(0,`rgba(${q},${a})`);
  x.strokeStyle=g;x.beginPath();const x0=m=='duel'&&p?w/2+22:22,x1=m=='duel'&&!p?w/2-22:w-22;
  for(let X=x0;X<=x1;X+=3){const u=X/w,y=h/2+(j-1.5)*5+h*.2*Math.sin(u*(p?9:7)+p*2+j*.22+t*(p?-.7:.6))*(.75+.25*Math.sin(t*.4+j));X==x0?x.moveTo(X,y):x.lineTo(X,y)}x.stroke()}})}
const D={waves,rings,mode},on=new Set,io=new IntersectionObserver(e=>e.forEach(i=>i.isIntersecting?on.add(i.target):on.delete(i.target)),{rootMargin:'80px'});
const cs=[...document.querySelectorAll('canvas[data-draw]')];cs.forEach(c=>{D[c.dataset.draw](c,20);io.observe(c)});
addEventListener('resize',()=>cs.forEach(c=>D[c.dataset.draw](c,20)));
const mc=document.querySelector('#morph'),r=document.querySelector('#fader'),sp=new Image;let hand=still,last=-1;
const show=v=>{const i=Math.round(v);if(i==last||!sp.naturalWidth)return;last=i;const x=mc.getContext('2d');x.imageSmoothingQuality='high';x.drawImage(sp,i%8*240,(i/8|0)*240,240,240,0,0,720,720)};
sp.onload=()=>show(+r.value);sp.src=mc.dataset.src;
r.addEventListener('input',()=>{hand=true;show(+r.value)});r.addEventListener('pointerdown',()=>hand=true);
if(!still){let p=0;const f=n=>{requestAnimationFrame(f);if(n-p<32)return;p=n;const t=20+n/1000;on.forEach(c=>c.dataset.draw&&D[c.dataset.draw](c,t));if(!hand){const v=21-21*Math.cos(n/2600);r.value=v;show(v)}};requestAnimationFrame(f)}
})();
