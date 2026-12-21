
const $=s=>document.querySelector(s),R=(n,d=4)=>+(+n).toFixed(d),U=()=>crypto.randomUUID(),pv=x=>x!==''&&!isNaN(+x)?+x:x;
const esc=s=>String(s??'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const P={play:'M7 4l13 8-13 8z',close:'M6 6l12 12M18 6L6 18',undo:'M9 7L4 12l5 5M4 12h10a6 6 0 016 6',redo:'M15 7l5 5-5 5M20 12H10a6 6 0 00-6 6',gear:'M4 7h10M18 7h2M4 17h2M10 17h10M14 4v6M6 14v6',arrow:'M5 3l14 8-6 2-2 6z',tf:'M7 3v14h14M3 7h14v14',copy:'M8 8h12v12H8zM16 8V4H4v12h4',trash:'M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13',x:'M5 5l14 14M19 5L5 19',plus:'M12 4v16M4 12h16',up:'M12 20V5M6 11l6-6 6 6',down:'M12 4v15M6 13l6 6 6-6',hatch:'M3 9l6-6M3 17L17 3M7 21L21 7M15 21l6-6',text:'M5 6h14M12 6v13',clock:'M12 4a8 8 0 100 16 8 8 0 000-16zM12 8v4l3 2',timer:'M9 2h6M12 2v3M12 7a7.5 7.5 0 100 15 7.5 7.5 0 000-15zM12 11v4l2 1',enter:'M5 4v8a2 2 0 002 2h10M13 10l4 4-4 4',chevr:'M9 6l6 6-6 6',chevd:'M6 9l6 6 6-6',tell:'M12 4a8 8 0 100 16 8 8 0 000-16zM12 9a3 3 0 100 6 3 3 0 000-6z',repeat:'M20 12a8 8 0 11-2.5-5.8M20 4v4h-4',swap:'M8 4v16M4 8l4-4 4 4M16 20V4M12 16l4 4 4-4',replace:'M4 8h15M15 4l4 4-4 4M20 16H5M9 12l-4 4 4 4',check:'M5 12l5 5 9-10',upload:'M12 16V4M7 9l5-5 5 5M4 20h16',braces:'M9 4C6 4 7 8 5 12c2 4 1 8 4 8M15 4c3 0 2 4 4 8-2 4-1 8-4 8'};
const ic=(n,c='')=>`<svg class="i${c?' '+c:''}" viewBox="0 0 24 24"><path d="${P[n]}"/></svg>`;
for(const[k,v]of Object.entries({undo:'undo',redo:'redo',play:'play',tstx:'close',gear:'gear',mv:'arrow',tf:'tf',dup:'copy',del:'trash',front:'up',back:'down'}))$('#'+k).innerHTML=ic(v);
const DEF={Solid:{disabled:false},Falling:{gravity:9,disabled:false},Friction:{friction:.2,disabled:false},Slowdown:{motionSlowdown:5,rotationSlowdown:.5,disabled:false},SpeedLimit:{maximumSpeed:10,disabled:false},Sliding:{direction:'both',isRotationAllowed:true,disabled:false},Drag:{disabled:false},AnalogStick:{speed:6,turnFriction:3,axes:'x and y',disabled:false}};
const MOVE={Moving:{vx:0,vy:0,angularVelocity:0,density:1,disabled:false},RotatingMotion:{vx:0,vy:0,rotationsPerSecond:0,disabled:false}};
let S,G=[],noVars=false,rev='',vrev='',cardId='',base='',saving=false,sel=-1,cur=null,mode='move',sheet='',tab='general',cam={x:0,y:0,z:1},W=1,H=1,hist=[],hi=0,taDirty=false;
const imgs=new Map(),L=()=>S.snapshot.library,A=()=>S.snapshot.actors,SP=()=>S.snapshot.sceneProperties;
const isBp=e=>!!e?.actorBlueprint?.components&&(!e.entryType||e.entryType=='actorBlueprint'),bps=()=>Object.entries(L()).filter(([,e])=>isBp(e));
const C=a=>L()[a.parentEntryId]?.actorBlueprint?.components,own=a=>(((a.bp||={}).components||={}).Body||={});
const bodyOf=a=>({x:0,y:0,angle:0,widthScale:1,heightScale:1,...C(a)?.Body,...a.bp?.components?.Body});
const bounds=c=>c.Body.editorBounds||{minX:-(c.Body.width||1)/2,maxX:(c.Body.width||1)/2,minY:-(c.Body.height||1)/2,maxY:(c.Body.height||1)/2};
const state=()=>JSON.stringify([S,G]),dirty=()=>!!cardId&&(taDirty||state()!==base);
// old sheet content fades out, then the new fades in. The swap itself stays synchronous:
// old nodes move into a click-through overlay, appended last so lookups find the new ones first.
function crossfade(el,on){el.querySelector(':scope>.xghost')?.remove();if(!on)return()=>{};
 const s=[...el.querySelectorAll('*')].filter(n=>n.scrollTop||n.scrollLeft).map(n=>[n,n.scrollTop,n.scrollLeft]),g=document.createElement('div');g.className='xghost';g.append(...el.childNodes);
 return()=>{const enter=n=>n.animate([{opacity:0},{opacity:1}],{duration:150,delay:90,fill:'backwards'});
  // header bits that look the same before and after (close button, title, handle) stay put
  const bar='.rh,.sh,.tabs,.ra',pair=(n,o)=>{if(n.matches(bar)&&o?.matches(bar)){o.style.background='none';o.style.borderColor='transparent';[...n.children].forEach((c,i)=>pair(c,o.children[i]))}
   else if(n.outerHTML==o?.outerHTML)o.style.visibility='hidden';else enter(n)};
  [...el.children].forEach((c,i)=>pair(c,g.children[i]));
  el.append(g);for(const[n,t,l]of s){n.scrollTop=t;n.scrollLeft=l}g.animate({opacity:0},{duration:90,fill:'forwards'}).onfinish=()=>g.remove()}}
function say(t){clearTimeout(say.t);$('#msg').hidden=!t;$('#msg').textContent=t;if(t)say.t=setTimeout(()=>$('#msg').hidden=true,6000)}
function commit(){const s=state();if(s!==hist[hi]){hist.splice(hi+1);hist.push(s);if(hist.length>40)hist.shift();hi=hist.length-1}bar()}
function step(d){if(!hist[hi+d])return;hi+=d;[S,G]=JSON.parse(hist[hi]);sel=-1;if(!isBp(L()[cur]))cur=null;all()}
function bar(){$('#undo').disabled=hi<1;$('#redo').disabled=hi>=hist.length-1;$('#save').disabled=saving||!dirty()}
// ---- drawing ----
const cv=$('#cv'),g=cv.getContext('2d'),ppu=()=>W/10.6*cam.z,toW=(x,y)=>({x:(x-W/2)/ppu()+cam.x,y:(y-H/2)/ppu()+cam.y});
const rgb=c=>`rgb(${c.r*255|0},${c.g*255|0},${c.b*255|0})`;
function img(b){let i=imgs.get(b);if(!i){i=new Image();i.onload=()=>{render();if(sheet=='bp'&&tab=='general')art()};i.src='data:image/png;base64,'+b;imgs.set(b,i)}return i.complete&&i.naturalWidth?i:null}
function frame(x,D,f){for(const l of D.drawData.layers){if(l.isVisible===false)continue;const fr=l.frames?.[Math.min(f,l.frames.length-1)];if(!fr)continue;
if(fr.fillPng&&fr.fillImageBounds){const i=img(fr.fillPng),r=fr.fillImageBounds,k=25.6;if(i)x.drawImage(i,r.minX/k,r.minY/k,(r.maxX-r.minX)/k,(r.maxY-r.minY)/k)}
x.lineWidth=.14;x.lineCap='round';for(const p of Array.isArray(fr.pathDataList)?fr.pathDataList:[]){if(!p.c||!p.p)continue;x.strokeStyle=`rgba(${p.c[0]*255|0},${p.c[1]*255|0},${p.c[2]*255|0},${p.c[3]})`;x.beginPath();x.moveTo(p.p[0],p.p[1]);p.bp?x.quadraticCurveTo(p.bp.x,p.bp.y,p.p[2],p.p[3]):x.lineTo(p.p[2],p.p[3]);x.stroke()}}}
function place2(a){const B=bodyOf(a);g.translate(B.x,B.y);g.rotate(B.angle*Math.PI/180);g.scale(B.widthScale,B.heightScale)}
// text as the engine draws it: line height = fontSize*fontSizeScale/10 (0.1..3) world units, wrapped to the body width
const TFONTS=['DMSans', 'Bore', 'BreiteGrotesk', 'Compagnon', 'CourierPrime', 'Glacier', 'HelicoCentrica', 'Overlay', 'Piazzolla', 'Synco', 'Tektur', 'YatraOne', 'Basteleur-Bold', 'Basteleur-Moonlight'];
for(const n of TFONTS)document.fonts.load('100px cf-'+n).then(()=>render(),()=>{});
function drawText(c,B){const t=c.Text,e=bounds(c),ws=Math.abs(B.widthScale),hs=Math.abs(B.heightScale),x0=e.minX*ws,w=(e.maxX-e.minX)*ws,y0=e.minY*hs,hh=(e.maxY-e.minY)*hs;
const sz=(t.fontSize??10)*(t.fontSizeScale??1),line=sz<1?.1:Math.min(sz,30)/10;g.save();g.scale(1/B.widthScale,1/B.heightScale);
g.font=`100px "cf-${TFONTS.includes(t.fontName)?t.fontName:'DMSans'}",cf-DMSans,sans-serif`;const m=g.measureText('Mg'),asc=m.fontBoundingBoxAscent,lh=asc+m.fontBoundingBoxDescent,k=line/lh,max=w/k,out=[];
const str=String(t.content??'').replace(/\$([A-Za-z0-9_]+)/g,(s,n)=>{const v=[...(c.LocalVariables?.localVariables||[]),...G].find(v=>v.name==n);return v?String(v.value??v.initialValue??0):s});
for(const par of str.split('\n')){let l='';for(const word of par.split(' ')){const tryl=l?l+' '+word:word;if(g.measureText(tryl).width<=max){l=tryl;continue}if(l)out.push(l);l='';for(const ch of word){if(l&&g.measureText(l+ch).width>max){out.push(l);l=''}l+=ch}}out.push(l)}
const col=t.color||{r:1,g:1,b:1,a:1},va=t.verticalAlignment,al=t.alignment,total=out.length*line,top=va=='middle'?y0+(hh-total)/2:va=='bottom'?y0+hh-total:y0;
g.globalAlpha*=t.opacity??1;if(t.visible===false)g.globalAlpha*=.25;g.fillStyle=`rgba(${col.r*255|0},${col.g*255|0},${col.b*255|0},${col.a??1})`;g.textBaseline='alphabetic';g.textAlign=al=='center'?'center':al=='right'?'right':'left';
const tx=al=='center'?x0+w/2:al=='right'?x0+w:x0;g.translate(tx,top);g.scale(k,k);out.forEach((l,i)=>g.fillText(l,0,i*lh+asc));g.restore()}
function render(){if(!S)return;const d=devicePixelRatio||1,p=ppu();g.setTransform(d,0,0,d,0,0);g.clearRect(0,0,W,H);g.setTransform(d*p,0,0,d*p,d*(W/2-cam.x*p),d*(H/2-cam.y*p));
const bgc=rgb(SP().backgroundColor);$('#stage').style.background=bgc;g.save();g.beginPath();g.roundRect(-5,-7,10,14,.3);g.fillStyle=bgc;g.fill();g.lineWidth=.04;g.strokeStyle='rgba(128,128,128,.7)';g.stroke();g.restore();
if(grid.on&&grid.show)drawGrid(p);
for(const a of A()){const c=C(a);if(!c?.Body)continue;const D=c.Drawing2;g.save();g.globalAlpha=bodyOf(a).visible===false?.25:(D?.opacity??1);place2(a);
if(c.Text)drawText(c,bodyOf(a));else if(D?.drawData?.layers)frame(g,D,(a.bp?.components?.Drawing2?.initialFrame??D.initialFrame??1)-1);else{const e=bounds(c);g.beginPath();g.rect(e.minX,e.minY,e.maxX-e.minX,e.maxY-e.minY);g.clip();g.strokeStyle='#999';g.lineWidth=(e.maxX-e.minX)/20;for(let i=-10;i<10;i++){g.beginPath();g.moveTo(e.minX+i*(e.maxX-e.minX)/6,e.maxY);g.lineTo(e.minX+(i+6)*(e.maxX-e.minX)/6,e.minY);g.stroke()}}g.restore()}
g.strokeStyle='#fff8';g.lineWidth=1.5/p;g.beginPath();g.roundRect(-4.9,-6.9,9.8,13.8,.25);g.stroke();
const a=A()[sel];if(a&&C(a)?.Body){const B=bodyOf(a),e=bounds(C(a));g.save();g.translate(B.x,B.y);g.rotate(B.angle*Math.PI/180);const x=e.minX*B.widthScale,y=e.minY*B.heightScale,w=(e.maxX-e.minX)*B.widthScale,h=(e.maxY-e.minY)*B.heightScale;g.strokeStyle='#000';g.lineWidth=3/p;g.strokeRect(x,y,w,h);g.strokeStyle='#fff';g.lineWidth=1/p;g.strokeRect(x,y,w,h);
if(mode=='tf'){g.lineWidth=2/p;g.strokeStyle='#000';g.fillStyle='#fff';const k=34/p,mx=x+w/2;g.beginPath();g.moveTo(mx,y);g.lineTo(mx,y-k);g.stroke();
for(const[key,hx,hy]of[['nw',x,y],['ne',x+w,y],['se',x+w,y+h],['sw',x,y+h],['rot',mx,y-k],['n',mx,y],['s',mx,y+h],['e',x+w,y+h/2],['w',x,y+h/2]]){const r=(key.length==2?11:key=='rot'?13:8)/p;g.beginPath();if(key.length==2||key=='rot')g.arc(hx,hy,r,0,7);else g.rect(hx-r,hy-r,2*r,2*r);g.fill();g.stroke();if(key=='rot'){g.beginPath();g.arc(hx,hy,r*.45,.3,5);g.stroke()}}}g.restore()}}
function size(){const r=$('#stage').getBoundingClientRect(),d=devicePixelRatio||1;W=r.width||1;H=r.height||1;cv.width=W*d;cv.height=H*d;render()}
function fit(){cam={x:0,y:0,z:Math.min(1,H/14.4/(W/10.6))};render()}
function hit(w){for(let i=A().length-1;i>=0;i--){const c=C(A()[i]);if(!c?.Body)continue;const B=bodyOf(A()[i]),e=bounds(c),r=-B.angle*Math.PI/180,dx=w.x-B.x,dy=w.y-B.y,x=(dx*Math.cos(r)-dy*Math.sin(r))/B.widthScale,y=(dx*Math.sin(r)+dy*Math.cos(r))/B.heightScale;if(x>=e.minX&&x<=e.maxX&&y>=e.minY&&y<=e.maxY)return i}return-1}
let fontState='loading…';
Promise.all(['400','700'].map(w=>document.fonts.load(w+' 16px Geist'))).then(r=>{const ok=r.every(x=>x.length&&x[0].status=='loaded');fontState=ok?'Geist loaded (embedded)':'FAILED: '+r.map(x=>x.length?x[0].status:'no match').join(', ');if(!ok)say('Embedded Geist did not load: '+fontState)}).catch(e=>{fontState='FAILED: '+e.message;say('Roboto: '+e.message)});
let grid={on:false,size:.25,show:true};try{Object.assign(grid,JSON.parse(localStorage.getItem('hal-grid')||'{}'))}catch(e){}
const saveGrid=()=>{try{localStorage.setItem('hal-grid',JSON.stringify(grid))}catch(e){}};
const gsz=()=>grid.size>0?grid.size:.25,sn=(v,s=gsz())=>Math.round(v/s)*s;
// snap an actor's origin so that its (rotated) bounding box edge or centre lands on a grid line
function snapMove(a,x,y){const B=bodyOf(a),e=bounds(C(a)),r=B.angle*Math.PI/180,c=Math.cos(r),s=Math.sin(r),xs=[],ys=[];
for(const[px,py]of[[e.minX,e.minY],[e.maxX,e.minY],[e.maxX,e.maxY],[e.minX,e.maxY]]){const u=px*B.widthScale,v=py*B.heightScale;xs.push(u*c-v*s);ys.push(u*s+v*c)}
const best=(o,lo,hi)=>{let d=null;for(const k of[lo,(lo+hi)/2,hi]){const t=o+k,dd=sn(t)-t;if(d===null||Math.abs(dd)<Math.abs(d))d=dd}return o+d};
return[best(x,Math.min(...xs),Math.max(...xs)),best(y,Math.min(...ys),Math.max(...ys))]}
function drawGrid(p){let s=gsz();while(s*p<10)s*=2;const x0=cam.x-W/2/p,x1=cam.x+W/2/p,y0=cam.y-H/2/p,y1=cam.y+H/2/p;g.lineWidth=1/p;
for(let pass=0;pass<2;pass++){g.strokeStyle=pass?'rgba(128,128,128,.55)':'rgba(128,128,128,.25)';g.beginPath();
for(let i=Math.ceil(x0/s);i<=x1/s;i++)if(!(i%4)==!!pass){g.moveTo(i*s,y0);g.lineTo(i*s,y1)}
for(let i=Math.ceil(y0/s);i<=y1/s;i++)if(!(i%4)==!!pass){g.moveTo(x0,i*s);g.lineTo(x1,i*s)}
g.stroke()}}
const pts=new Map();let drag=null,pinch=null;
const ZMIN=.02,ZMAX=60,clampZ=z=>Math.min(ZMAX,Math.max(ZMIN,z));
const mid=()=>{const[a,b]=[...pts.values()];return{d:Math.hypot(a[0]-b[0],a[1]-b[1])||1,x:(a[0]+b[0])/2,y:(a[1]+b[1])/2}};
// zoom so the world point under (sx,sy) stays under (tx,ty)
function zoomAt(sx,sy,tx,ty,z){const w=toW(sx,sy);cam.z=clampZ(z);cam.x=w.x-(tx-W/2)/ppu();cam.y=w.y-(ty-H/2)/ppu()}
function pick(i){if(i<0||i>=A().length)return;sel=i;cur=A()[i].parentEntryId;chrome();render()}
// resize handles of the selected actor, in its own (rotated, scaled) frame: [key, x, y, sx, sy]
function handles(a){const B=bodyOf(a),e=bounds(C(a)),x0=e.minX*B.widthScale,x1=e.maxX*B.widthScale,y0=e.minY*B.heightScale,y1=e.maxY*B.heightScale,mx=(x0+x1)/2,my=(y0+y1)/2,k=34/ppu();
return{B,e,list:[['se',x1,y1,1,1],['sw',x0,y1,-1,1],['ne',x1,y0,1,-1],['nw',x0,y0,-1,-1],['rot',mx,y0-k,0,0],['e',x1,my,1,0],['w',x0,my,-1,0],['s',mx,y1,0,1],['n',mx,y0,0,-1]]}}
function hitHandle(a,w){const{B,list}=handles(a),r=B.angle*Math.PI/180,c=Math.cos(r),s=Math.sin(r);
for(const h of list){const hx=B.x+h[1]*c-h[2]*s,hy=B.y+h[1]*s+h[2]*c;if(Math.hypot(w.x-hx,w.y-hy)*ppu()<26)return h}return null}
function resize(d,w){const{B,e,h}=d,r=B.angle*Math.PI/180,c=Math.cos(r),s=Math.sin(r),dx=w.x-B.x,dy=w.y-B.y,b=own(d.a);
if(h[0]=='rot'){let an=Math.atan2(dy,dx)*180/Math.PI+90;if(grid.on)an=Math.round(an/15)*15;b.angle=R(an,3);return}
const spx=(e.maxX-e.minX)||1,spy=(e.maxY-e.minY)||1,sx=h[3],sy=h[4];
let lx=dx*c+dy*s,ly=-dx*s+dy*c;
if(grid.on&&(!sx||!sy)){const q=((B.angle%360)+360)%360;if(q<1e-6||q>360-1e-6){if(sx)lx=sn(w.x)-B.x;if(sy)ly=sn(w.y)-B.y}}
const ax=sx?(sx>0?e.minX:e.maxX)*B.widthScale:0,ay=sy?(sy>0?e.minY:e.maxY)*B.heightScale:0;
let nw=B.widthScale,nh=B.heightScale;
if(sx&&sy){const k=(sx*(lx-ax)/(spx*B.widthScale)+sy*(ly-ay)/(spy*B.heightScale))/2;nw=Math.max(.001,B.widthScale*k);nh=Math.max(.001,B.heightScale*k)}
else if(sx)nw=Math.max(.001,sx*(lx-ax)/spx);else nh=Math.max(.001,sy*(ly-ay)/spy);
if(grid.on){const g0=gsz();if(sx&&sy){nw=Math.max(g0,sn(nw*spx))/spx;nh=B.heightScale*nw/B.widthScale}else if(sx)nw=Math.max(g0,sn(nw*spx))/spx;else nh=Math.max(g0,sn(nh*spy))/spy}
// keep the opposite edge where it was
const ox=sx?ax-(sx>0?e.minX:e.maxX)*nw:0,oy=sy?ay-(sy>0?e.minY:e.maxY)*nh:0;
b.widthScale=R(nw,5);b.heightScale=R(nh,5);b.x=R(B.x+ox*c-oy*s,5);b.y=R(B.y+ox*s+oy*c,5)}
cv.onpointerdown=e=>{cv.setPointerCapture(e.pointerId);pts.set(e.pointerId,[e.offsetX,e.offsetY]);
if(pts.size>=2){drag=null;pinch=mid();return}
const w=toW(e.offsetX,e.offsetY),a=A()[sel];
if(mode=='tf'&&a&&C(a)?.Body){const h=hitHandle(a,w);if(h){drag={tf:1,a,h,B:{...bodyOf(a)},e:bounds(C(a))};return}}
const i=hit(w);
// selection waits for pointer-up (a tap) or a real drag, so a pinch never closes the tools
if(i>=0){const B=bodyOf(A()[i]);drag={a:A()[i],i,dx:B.x-w.x,dy:B.y-w.y,sx:e.offsetX,sy:e.offsetY}}
else drag={pan:1,sx:e.offsetX,sy:e.offsetY,cx:cam.x,cy:cam.y}};
cv.onpointermove=e=>{if(!pts.has(e.pointerId))return;pts.set(e.pointerId,[e.offsetX,e.offsetY]);
if(pts.size>=2){const m=mid();if(!pinch)pinch=m;zoomAt(pinch.x,pinch.y,m.x,m.y,cam.z*m.d/pinch.d);pinch=m;render();return}
if(!drag)return;
if(drag.tf){resize(drag,toW(e.offsetX,e.offsetY));render();return}
if(!drag.moved&&Math.hypot(e.offsetX-drag.sx,e.offsetY-drag.sy)<6)return;drag.moved=1;
if(drag.pan){cam.x=drag.cx-(e.offsetX-drag.sx)/ppu();cam.y=drag.cy-(e.offsetY-drag.sy)/ppu()}
else{if(sel!=drag.i)pick(drag.i);const w=toW(e.offsetX,e.offsetY),b=own(drag.a);let nx=w.x+drag.dx,ny=w.y+drag.dy;if(grid.on)[nx,ny]=snapMove(drag.a,nx,ny);b.x=R(nx,5);b.y=R(ny,5)}
render()};
cv.onpointerup=cv.onpointercancel=e=>{pts.delete(e.pointerId);if(pts.size==1){pinch=null;drag=null;return}
if(!pts.size){const d=drag;drag=null;pinch=null;if(d&&e.type=='pointerup'&&!d.moved&&!d.tf){if(d.pan){if(sel>=0){sel=-1;chrome();render()}}else pick(d.i)}commit()}};
cv.onwheel=e=>{e.preventDefault();zoomAt(e.offsetX,e.offsetY,e.offsetX,e.offsetY,cam.z*(e.deltaY<0?1.15:1/1.15));render()};
// ---- chrome ----
const thumb=e=>e.base64Png?`<img class="th" src="data:image/png;base64,${esc(e.base64Png)}">`:'<span class="th"></span>';
function chrome(){const a=A()[sel];$('#strip').innerHTML=`<button id="plus">${ic('plus')}</button>`+bps().map(([i,e])=>`<button data-bp="${esc(i)}" class="${i==cur?'on':''}">${e.base64Png?thumb(e):esc(e.title)}</button>`).join('');
for(const i of['t1','t2','t3'])$('#'+i).hidden=!a;const e=L()[a?a.parentEntryId:cur];$('#actor').hidden=!a&&!e;$('#mv').classList.toggle('on',mode=='move');$('#tf').classList.toggle('on',mode=='tf');
if(a||e){$('#actor').innerHTML=e?`${thumb(e)}<b class="grow">${esc(e.title)}</b><button class="out" id="edit">Edit Blueprint</button>`:'<b class="grow">Missing blueprint</b>'}bar()}
const nextId=()=>String(Math.max(-1,...A().map(a=>+a.actorId||0))+1);
function add(id,px,py){const b=L()[id].actorBlueprint.components;if(!b.Body)return say('This blueprint has no Body.');A().push({actorId:nextId(),parentEntryId:id,bp:{components:{Body:{x:R(px??cam.x,3),y:R(py??cam.y,3),angle:0,widthScale:b.Body.widthScale,heightScale:b.Body.heightScale},Drawing2:{initialFrame:b.Drawing2?.initialFrame||1}}}});sel=A().length-1;cur=id;if(px!=null&&grid.on){const a=A()[sel],[nx,ny]=snapMove(a,px,py),Bd=a.bp.components.Body;Bd.x=R(nx,3);Bd.y=R(ny,3)}}
function newBp(text){const id=U(),n=bps().length+1,c={Body:{x:0,y:0,angle:0,width:1,height:1,widthScale:1,heightScale:1,visible:true,relativeToCamera:false,layerName:'main',fixtures:[],editorBounds:{minX:-.5,maxX:.5,minY:-.5,maxY:.5},disabled:false}};
if(text)c.Text={content:'Text',visible:true,order:1,fontName:'DMSans',fontSize:10,fontSizeScale:1,emsPerLine:10,alignment:'center',color:{r:1,g:1,b:1,a:1},disabled:false};
L()[id]={entryId:id,entryType:'actorBlueprint',title:(text?'Text ':'Empty blueprint ')+n,titleEdited:true,actorBlueprint:{components:c}};add(id)}
const fields=(c,k)=>Object.entries(c[k]).filter(([n,v])=>n!='disabled'&&['number','string','boolean'].includes(typeof v)).map(([n,v])=>`<div class="row"><label>${esc(n.replace(/([A-Z])/g,' $1').toLowerCase())}</label><input data-c="${esc(k)}" data-f="${esc(n)}" data-ty="${typeof v}" ${typeof v=='boolean'?`type="checkbox" style="width:24px" ${v?'checked':''}`:`value="${esc(v)}"`}></div>`).join('');
function textEditor(c){const t=c.Text,at=(f,ty)=>`data-c="Text" data-f="${f}" data-ty="${ty}"`,row=(l,h)=>`<div class="row"><label>${l}</label>${h}</div>`;
const sel=(f,o,v)=>`<select ${at(f,'string')}>${(o.includes(v)?o:[v,...o]).map(x=>`<option ${x==v?'selected':''}>${esc(x)}</option>`).join('')}</select>`,num=(f,v)=>`<input type="number" step="any" ${at(f,'number')} value="${v}">`;
const col=t.color||{r:1,g:1,b:1};
return`<textarea ${at('content','string')} style="height:110px;font:16px cf-DMSans,sans-serif;white-space:pre-wrap">${esc(t.content??'')}</textarea>`
+row('Font',sel('fontName',TFONTS,t.fontName||'DMSans'))+row('Size',num('fontSize',t.fontSize??10))+row('Size scale',num('fontSizeScale',t.fontSizeScale??1))
+row('Align',sel('alignment',['left','center','right'],t.alignment||'left'))+row('Vertical',sel('verticalAlignment',['top','middle','bottom'],t.verticalAlignment||'top'))
+row('Color',`<input type="color" ${at('color','color')} value="#${[col.r,col.g,col.b].map(v=>Math.round(v*255).toString(16).padStart(2,'0')).join('')}">`)
+(t.backgroundColor?row('Background',`<input type="color" ${at('backgroundColor','color')} value="#${['r','g','b'].map(k=>Math.round(t.backgroundColor[k]*255).toString(16).padStart(2,'0')).join('')}">`):'')+(t.emsPerLine!=null?row('Ems per line',num('emsPerLine',t.emsPerLine)):'')+row('Opacity',num('opacity',t.opacity??1))+row('Order',num('order',t.order??1))+row('Visible',`<input type="checkbox" style="width:24px" ${at('visible','boolean')} ${t.visible===false?'':'checked'}>`)}

// ---- rule sentences ---------------------------------------------------------
// Wording follows the Castle app's own rule renderer (recovered from its JS bundle),
// so "Repeat every 0.0167 seconds / If actor variable $just equals 1" reads the same here.
const RULES=(()=>{  // everything lives in here so none of these short names can collide with the page's own
const CMP={equal:'equals','not equal':'does not equal','greater than':'is greater than','greater or equal':'is greater than or equal to','less than':'is less than','less or equal':'is less than or equal to'};
const BEH={RotatingMotion:'Fixed motion',VideoCamera:'Video camera',VideoCameraFeature:'Camera feature',Body:'Layout',Solid:'Solid',Moving:'Motion',Friction:'Friction',Slowdown:'Slow down',SpeedLimit:'Speed limit',Sliding:'Axis lock',AnalogStick:'Analog stick',Falling:'Gravity',Bouncy:'Bounce',Drawing2:'Drawing',Text:'Text',Tags:'Tags',Counter:'Counter',Drag:'Drag',Rules:'Rules',LocalVariables:'Variables',Sling:'Slingshot',Tilt:'Tilt',Camera:'Camera',Music:'Music',Link:'Portal',Shared:'Shared',Styles:'Styles',Script:'Script'};
// behaviorId -> component, read from AllBehaviors::byId in libcastle-core.so
const BID={1:'Body',5:'Solid',6:'Bouncy',7:'Moving',8:'Falling',9:'Sliding',10:'Slowdown',11:'Friction',12:'SpeedLimit',13:'RotatingMotion',14:'Sling',15:'Drag',16:'Rules',17:'Tags',18:'Counter',19:'Text',20:'Drawing2',21:'AnalogStick',22:'Music',23:'LocalVariables',24:'Camera',25:'Tilt',26:'Link',27:'VideoCamera',28:'VideoCameraFeature',29:'Script',30:'Styles',31:'Shared'};
const POWNER={x:'Body',y:'Body',angle:'Body',widthScale:'Body',heightScale:'Body',vx:'Moving',vy:'Moving',angularVelocity:'Moving',density:'Moving',rotationsPerSecond:'Moving',currentFrame:'Drawing2',initialFrame:'Drawing2',framesPerSecond:'Drawing2',playMode:'Drawing2',loopStartFrame:'Drawing2',loopEndFrame:'Drawing2',content:'Text',fontSize:'Text',fontName:'Text',alignment:'Text',tagsString:'Tags',gravity:'Falling',friction:'Friction',maximumSpeed:'SpeedLimit',motionSlowdown:'Slowdown',rotationSlowdown:'Slowdown',speed:'AnalogStick',zoom:'Camera'};
const PL={angle:'Rotation',borderRadius:'Border Radius',borderWidth:'Border Width',density:'Density',dropShadowOffsetX:'Shadow X Offset',dropShadowOffsetY:'Shadow Y Offset',dropShadowOpacity:'Shadow Opacity',framesPerSecond:'Frames per second',heightScale:'Height Scale',maxValue:'Maximum value',minValue:'Minimum value',offsetX:'Offset X',offsetY:'Offset Y',opacity:'Opacity',paddingBottom:'Padding Bottom',paddingLeft:'Padding Left',paddingRight:'Padding Right',paddingTop:'Padding Top',value:'Initial value',vx:'X velocity',vy:'Y velocity',widthScale:'Width Scale',x:'X Position',y:'Y Position',zoom:'Zoom'};
const ACT={self:'My own',creator:'Creator',closest:'Closest',other:'Other',teller:'Teller'};
let RC={vars:{},bp:{},cards:{}};  // lookup context for the blueprint being shown
const rcSet=(c,vars,bp)=>{RC={vars:{},bp:bp||{},cards:{}};for(const v of vars||[])RC.vars[v.id]=v.name;for(const v of c?.LocalVariables?.localVariables||[])RC.vars[v.id??v.variableId]=v.name};
const fmt=n=>String(+(+n).toPrecision(6)),isN=v=>v&&typeof v=='object'&&typeof v.name=='string',isId=s=>typeof s=='string'&&/^[0-9a-f]{8}-[0-9a-f]{4}-/i.test(s);
const human=s=>{s=String(s).replace(/([A-Z])/g,' $1').toLowerCase();return s[0].toUpperCase()+s.slice(1)},plabel=k=>PL[k]||human(k);
const behName=(id,prop)=>{const k=BID[id]||POWNER[prop];return k?(BEH[k]||k):'behavior #'+id};
const vname=r=>{const id=r&&typeof r=='object'?r.id:r;const n=RC.vars[id];return '$'+(n??(typeof id=='string'&&!isId(id)?id:'(variable)'))},isActor=r=>r&&typeof r=='object'&&r.scope=='actor';
const tag=t=>t?'#'+String(t).replace(/^#/,''):'any tag',plural=(n,w)=>w+(n===1?'':'s'),sw=c=>`<i class="sw" style="background:rgb(${c.r*255|0},${c.g*255|0},${c.b*255|0})"></i>`,P=s=>`<span class="pv">${esc(s)}</span>`;
const isCol=v=>v&&typeof v=='object'&&v.r!==undefined&&v.g!==undefined;
// an expression as readable maths
function ex(e){
 if(e==null)return'(none)';if(typeof e=='number')return fmt(e);if(typeof e=='boolean')return e?'on':'off';
 if(typeof e=='string')return isId(e)?vname(e):e;if(isCol(e))return'color';
 const t=e.expressionType,p=e.params||{};
 switch(t){
  case'number':return ex(p.value);
  case'variable':return vname(p.variableId);
  case'+':case'-':case'*':case'/':case'%':case'^':return`(${ex(p.lhs)} ${t} ${ex(p.rhs)})`;
  case'random':{const a=Object.values(p);return`Random from ${ex(p.min??a[0])} to ${ex(p.max??a[1])}`}
  case'behavior property':{const r=p.actorRef,k=r?.kind??r??'self';return`${ACT[k]||k}${r?.tag?' '+tag(r.tag):''}: ${behName(p.behaviorId,p.propertyName)}: ${plabel(p.propertyName)}`}
  case'number of actors':return p.tag?`The number of actors tagged ${tag(p.tag)}`:'The total number of actors';
  case'time':return'⏰';
  case'clamp':{const a=Object.values(p);return`(${ex(a[0])} clamped between ${ex(a[1])} and ${ex(a[2])})`}
  case'mix':{const a=Object.values(p);return`(${ex(a[0])} mixed by ${ex(a[1])} and ${ex(a[2])})`}
  case'smooth':{const a=Object.values(p);return`Smooth ${ex(a[0])} with smoothing ${ex(a[1])}`}
  case'log':{const a=Object.values(p);return`Log base ${ex(a[0])} of ${ex(a[1])}`}
  case'touch x':return'Touch X';case'touch y':return'Touch Y';
 }
 const a=Object.values(p);return a.length?`${t||'?'}(${a.map(ex).join(', ')})`:String(t||'?');
}
// value shown as an editable-looking chip (colours as swatches)
const val=v=>isCol(v)?sw(v):P(ex(v));
const cmp=c=>CMP[c]||c||'equals';
const unit=(it,n)=>it==null||it=='second'?plural(typeof n=='number'?n:0,'second'):it;
// the text of a trigger (After 'When'); trigger and response names overlap (create, destroy, script message), so they are kept apart
function trigger(n){
 const p=n.params||{};let t;
 switch(n.name){
 case'collide':t=`this collides with ${p.tag?'tag '+P(tag(p.tag)):'any actor'}`;break;
 case'tap':t='this is tapped';break;case'press':t='this is pressed';break;
 case'touch down':t='a touch begins on this';break;case'touch up':t='a touch ends on this';break;
 case'drag start':t='a drag starts on this';break;case'drag stop':t='a drag stops on this';break;
 case'sling':t='this is slung';break;case'sling start':t='the sling gesture starts';break;
 case'analog stick begins':t='analog stick input begins';break;case'analog stick ends':t='analog stick input ends';break;
 case'create':t='this is created';break;case'destroy':t='this is destroyed';break;
 case'load':t='this shared actor is loaded';break;case'unload':t='this shared actor is unloaded';break;
 case'gain tag':t=p.tag?`this gains the tag ${P(tag(p.tag))}`:'this gains a tag';break;
 case'lose tag':t=p.tag?`this loses the tag ${P(tag(p.tag))}`:'this loses a tag';break;
 case'variable reaches value':t=`variable ${P(vname(p.variableId))} ${cmp(p.comparison)} ${val(p.value)}`;break;
 case'variable changes':t=`variable changes: ${P(vname(p.variableId))}`;break;
 case'ticker changes':t=`ticker changes: ${P(vname(p.variableId))}`;break;
 case'snapshot taken':t='a snapshot is taken';break;
 case'counter reaches value':t=`the actor's counter ${cmp(p.comparison)} ${val(p.value)}`;break;case'counter changes':t="the actor's counter changes";break;
 case'velocity changes':t='x or y velocity changes';break;case'stops moving':t='this stops moving';break;
 case'enter camera viewport':t='this enters the camera viewport';break;case'exit camera viewport':t='this exits the camera viewport';break;
 case'clock reaches beat':t=`the clock reaches a ${P(p.intervalType||'beat')}`;break;case'clock reaches bar':t='the clock reaches a bar';break;
 case'track plays note':t=`a track plays a note: ${val(p.trackIndex)}`;break;
 case'animation loop':t='the animation loops';break;case'animation end':t='the animation ends';break;
 case'animation reaches frame':t=`the animation frame ${cmp(p.comparison)} ${val(p.frame)}`;break;case'animation frame changes':t='the animation frame changes';break;
 default:t=esc(human(n.name).toLowerCase())}
 return t;
}
// the nodes nested under a node, in display order; the text of node n (conditions render inline)
function sentence(n){
 const p=n.params||{},nm=n.name,kids=[];let t;
 switch(nm){
 // ---- control flow
 case'if':t=`If ${p.condition?sentence(p.condition)[0]:'(empty condition)'}`;kids.push([null,p.then],['Otherwise',p.else]);break;
 case'repeat':t=`Repeat ${val(p.count)} times`;kids.push([null,p.body]);break;
 case'infinite repeat':t=`Repeat every ${val(p.interval)} ${P(unit(p.intervalType,p.interval))}`;kids.push([null,p.body]);break;
 case'stop repeating':t='Stop repeating';break;
 case'wait':t=(p.intervalType==null||p.intervalType=='second')?`Wait for ${val(p.duration)} ${P(unit('second',p.duration))}`:`Wait until next ${P(p.intervalType)}`;break;
 case'act on':case'act on closest':{const cl=nm=='act on closest',r=p.relation||'all';
  const who=cl?(r=='created'?'the closest actor I created':r=='creator'?'the actor that created me':'the closest actor'):(r=='creator'?'the actor that created me':r=='created'?'all actors I created':'all actors');
  t=`Tell ${who}${p.tag!==undefined&&p.tag!==''||!cl&&r=='all'&&p.tag?` with tag ${P(tag(p.tag))}`:''} to perform`;kids.push([null,p.body]);break}
 case'act on other':t='Tell the colliding actor to perform';kids.push([null,p.body]);break;
 // ---- conditions
 case'coin flip':t=`a coin flip shows heads with probability ${val(p.probability)}`;break;
 case'is colliding':t=`this is colliding with ${p.tag?'tag '+P(tag(p.tag)):'any tag'}`;break;
 case'exists':{const x=p.actor,k=x?.kind??x;t=`actor exists: ${P((ACT[k]||k||'Myself')+(x?.tag?' #'+x.tag:''))}`;break}
 case'expression meets condition':t=`expression meets condition: ${val(p.lhs)} ${cmp(p.comparison)} ${val(p.rhs)}`;break;
 case'is in screen':t=`this is being played ${P({party:'from a party',feed:'in a feed',editor:'in the editor'}[p.screenType]||p.screenType||'')}`;break;
 case'variable meets condition':t=`${isActor(p.variableId)?'actor variable':'variable'} ${P(vname(p.variableId))} ${cmp(p.comparison)} ${val(p.value)}`;break;
 case'counter meets condition':t=`the actor's counter ${cmp(p.comparison)} ${val(p.value)}`;break;
 case'shared actor created by player':t='this shared actor is owned by the current device';break;
 case'has tag':t=`this has a tag: ${P(tag(p.tag))}`;break;case'does not have tag':t=`this does not have a tag: ${P(tag(p.tag))}`;break;
 case'is in camera viewport':t='this is in the camera viewport';break;
 case'animation frame meets condition':t=`the animation frame ${cmp(p.comparison)} ${val(p.frame)}`;break;
 case'is layer visible':t=`artwork layer ${val(p.layer)} is visible`;break;
 // ---- behaviours, variables, counters
 case'set behavior property':t=`Modify ${P(behName(p.behaviorId,p.propertyName))} property ${P(plabel(p.propertyName))} to ${val(p.value)}${p.relative?' (relative)':''}`;break;
 case'enable behavior':case'disable behavior':t=`${nm=='enable behavior'?'Enable':'Disable'} behavior ${P(behName(p.behaviorId))}`;break;
 case'reset variable':t=`Reset variable ${P(vname(p.variableId))}`;break;
 case'set variable':t=`Modify ${isActor(p.variableId)?'actor variable':'variable'} ${P(vname(p.variableId))} to ${val(p.setToValue)}${p.relative?' (relative)':''}`;break;
 case'change variable':t=`Adjust variable ${P(vname(p.variableId))} by ${val(p.changeBy)}`;break;
 case'modify ticker':t=`Modify ticker ${P(vname(p.variableId))} by adding ${val(p.byValue)}`;break;
 case'reset ticker':t=`Reset ticker ${P(vname(p.variableId))}`;break;
 case'set counter':t=`Set the actor's counter to ${val(p.setToValue)}${p.relative?' (relative)':''}`;break;
 case'change counter':t=`Adjust the actor's counter by ${val(p.changeBy)}`;break;
 case'reset all variables':t='Reset all variables';break;
 case'set random seed':t=`Set random seed to ${val(p.seed)}`;break;
 case'add tag':case'remove tag':{const ts=String(p.tag??'').split(/\s+/).filter(Boolean);t=`${nm=='add tag'?'Add':'Remove'} ${ts.length>1?'tags':'tag'} ${P(ts.map(tag).join(', ')||'(select tag)')}`;break}
 // ---- movement, sound, camera
 case'move toward own angle':t=`Move toward my own angle with speed ${val(p.speed)}`;break;
 case'move toward actor':t=`Move toward ${P(tag(p.tag))} at speed ${val(p.speed)}`;break;
 case'face direction of motion':t=`Turn ${val(p.lerp)} towards my direction of motion`;break;
 case'play sound':t=`Play sound at volume ${val(p.amplitude)}, rate ${val(p.playbackRate)}, pan ${val(p.pan)}`;break;
 case'stop all sound':t='Stop all sound';break;case'vibrate device':t=`Vibrate the device with style ${val(p.style)}`;break;
 case'set clock tempo':t=`Set the clock tempo to ${val(p.tempo)} bpm`;break;
 case'mute track':t=`Mute track ${val(p.trackIndex)}`;break;case'unmute track':t=`Unmute track ${val(p.trackIndex)}`;break;case'stop track':t=`Stop track ${val(p.trackIndex)}`;break;
 case'follow with camera':t='Follow this with the camera';break;
 case'move to back':t='Move this actor to the back';break;case'move to front':t='Move this actor to the front';break;
 case'set shared ownership':t=`Change shared control to ${P(p.control=='session'||p.control=='session controlled'?'session controlled':'player controlled')}`;break;
 // ---- cards, actors, text
 case'send player to card':t=`Send player to card: ${P(p.card?.cardId&&[...document.querySelectorAll('#card option')].find(o=>o.value==p.card.cardId)?.textContent||'(card)')}`;break;
 case'send player to last update card':t='Send player to the most recent update card';break;
 case'restart scene':t='Restart this card';break;
 case'create':{const bp=p.entryId&&RC.bp?.[p.entryId];const cs=p.coordinateSystem;
  const at=cs=='relative position'?` at offset (${ex(p.xOffset??0)}, ${ex(p.yOffset??0)})`:cs=='relative angle and distance'?` at angle ${ex(p.angle??0)}, distance ${ex(p.distance??0)}`:cs=='absolute position'?` at (${ex(p.xAbsolute??0)}, ${ex(p.yAbsolute??0)})`:'';
  t=`Create ${P(bp||'actor')}${at?P(at):''}`;kids.push([null,p.body||p.action]);break}
 case'create text':{const act=p.action,tap=act=='perform response'?'performs response':act=='dismiss'?'dismisses':'does nothing';
  t=`Create text box ${P('"'+(p.content??'')+'"')} with colors ${isCol(p.foregroundColor)?sw(p.foregroundColor):''}${isCol(p.backgroundColor)?sw(p.backgroundColor):''} that ${P(tap)} when tapped${act=='perform response'?':':''}`;
  if(act=='perform response')kids.push([null,p.response||p.body]);break}
 case'script message':t=`Send the script the message: ${val(p.message)}`;break;
 case'destroy':t='Destroy this actor';break;case'hide text':t='Hide all text boxes';break;case'show':t='Show this text';break;case'hide':t='Hide this text';break;
 case'share text':t=`Offer to share text ${val(p.message)}`;break;
 case'send message to party':t=`Send message to the party ${val(p.message)}`;break;
 case'set layer visible':t=`Set artwork layer visibility to ${val(p.visible)} for layer ${val(p.layer)}`;break;
 case'log':t=`Print ${p.level=='error'?'an error':'a log'}: ${val(p.message)}`;break;
 case'note':t=`<span class="nt">Note: ${esc(p.note??p.text??p.message??'')}</span>`;break;
 default:{ // anything not in the table: name + its plain params, like before
  const sc=Object.entries(p).filter(([k,v])=>!isN(v)&&k!='nextResponse').map(([k,v])=>`${human(k).toLowerCase()} ${ex(v)}`).join(', ');
  t=`${esc(human(nm))}${sc?` <span class="un">${esc(sc)}</span>`:''}`;
  for(const[k,v]of Object.entries(p))if(isN(v)&&k!='nextResponse')kids.push([null,v])}}
 return[t,kids];
}
// a chain of responses at one depth; the first line of a level gets the arrow marker, later ones line up under it
function chain(n,d,first,out){
 let arrow=first;
 for(let i=0;isN(n)&&i<80;i++,n=n.params?.nextResponse){
  const[t,kids]=sentence(n);
  out.push(`<div class="ln" style="padding-left:${d*22}px"><span class="ar">${arrow?ic('enter','s'):''}</span>${t}</div>`);arrow=false;
  for(const[lead,k]of kids)if(isN(k)){if(lead)out.push(`<div class="ln" style="padding-left:${d*22}px"><span class="ar"></span><span class="un">${lead}</span></div>`);chain(k,d+1,true,out)}
 }
}
function ruleHtml(r){
 const out=[],tr=r.trigger;
 const t=isN(tr)?trigger(tr):'(empty trigger)';
 out.push(`<div class="ln"><b>${tr?.name=='press'?'While':'When'}</b> ${t}</div>`);
 chain(r.response,1,true,out);return`<div class="rl">${out.join('')}</div>`;
}

function ruleSafe(r){try{return ruleHtml(r)}catch(e){return`<div class="rl"><div class="ln"><b>When</b> ${esc(r?.trigger?.name)} <span class="un">(could not render this rule)</span></div></div>`}}
return{html:ruleSafe,set:rcSet,ex,vname,beh:behName,pl:plabel}})();
