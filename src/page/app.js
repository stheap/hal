const seg=(name,opts,val)=>`<div class="seg">`+opts.map(([v,t])=>`<button data-seg="${name}" data-v="${v}" class="${v==val?'on':''}">${t}</button>`).join('')+'</div>';
const lifeSel=(v,i)=>{const cur=v.lifetime||(v.persistent?'user':'deck');return`<select data-var="global" data-i="${i}" data-f="lifetime">`+[['deck','Deck'],['user','Persistent'],...(cur=='ticker'?[['ticker','Ticker']]:[])].map(([k,t])=>`<option value="${k}" ${k==cur?'selected':''}>${t}</option>`).join('')+'</select>'};
const varRows=(list,kind,valKey)=>list.map((v,i)=>`<div class="row"><input class="grow" data-var="${kind}" data-i="${i}" data-f="name" value="${esc(v.name)}"><input data-var="${kind}" data-i="${i}" data-f="${valKey}" value="${esc(v[valKey])}">${kind=='global'?lifeSel(v,i):''}<button data-vdel="${kind}" data-i="${i}">${ic('x')}</button></div>`).join('');
function art(){const D=L()[cur]?.actorBlueprint.components.Drawing2;document.querySelectorAll('.art canvas').forEach(c=>{const x=c.getContext('2d'),b=D.drawData.framesBounds?.[+c.dataset.f]||bounds(L()[cur].actorBlueprint.components),s=84/Math.max(b.maxX-b.minX,b.maxY-b.minY,.01);x.setTransform(s,0,0,s,42-(b.minX+b.maxX)/2*s,42-(b.minY+b.maxY)/2*s);x.clearRect(-99,-99,198,198);frame(x,D,+c.dataset.f)})}
function sheetBp(){const e=L()[cur],c=e.actorBlueprint.components,D=c.Drawing2;let h='';
if(tab=='general'){const n=D?.drawData?.layers?.[0]?.frames?.length||0;
if(n)h+=`<div class="sec">Artwork<div class="art" style="margin-top:12px">`+Array.from({length:n},(_,i)=>`<div><canvas width="84" height="84" data-f="${i}"></canvas><span>${i+1}</span></div>`).join('')+`</div><div class="row"><label>Play when created</label>${seg('play',[['still','Still'],['play once','Once'],['loop','Loop']],D.playMode)}</div>${[['framesPerSecond','Frames per second'],['opacity','Opacity']].map(([k,t])=>`<div class="row"><label>${t}</label><input data-c="Drawing2" data-f="${k}" data-ty="number" value="${esc(D[k]??1)}"></div>`).join('')}</div>`;
if(c.Text)h+=`<div class="sec">Text${textEditor(c)}</div>`;
h+=`<div class="sec">Tags${tagSec(c.Tags?.tagsString)}</div><div class="sec">Raw components <select id="raw"><option value="">choose…</option>${Object.keys(c).map(k=>`<option>${esc(k)}</option>`).join('')}</select><div id="rawbox"></div></div>`}
if(tab=='movement'){const m=c.Moving?'Moving':c.RotatingMotion?'RotatingMotion':'';
h+=`<div class="sec"><select id="addc" style="width:100%"><option value="">+ Add physics or controls</option>${Object.keys(DEF).filter(k=>!c[k]).map(k=>`<option>${k}</option>`).join('')}</select><div class="box">Motion<div style="margin:10px 0">${seg('motion',[['','None'],['RotatingMotion','Fixed'],['Moving','Dynamic']],m)}</div>${m?fields(c,m):''}</div>${Object.keys(DEF).filter(k=>c[k]).map(k=>`<div class="box"><div class="row"><b class="grow">${k}</b><button data-rm="${k}">${ic('x')}</button></div>${fields(c,k)}</div>`).join('')}</div>`}
if(tab=='logic')h=`<div class="sec"><div class="row"><b class="grow">Rules</b><button class="sq" data-re="new">+</button></div>${(RULES.set(c,G,Object.fromEntries(bps().map(([i,e])=>[i,e.title]))),RE.html(c))}</div><div class="sec"><div class="row"><b class="grow">Variables</b><button class="sq" id="addlv">+</button></div>${varRows(c.LocalVariables?.localVariables||[],'local','value')}</div>`;
return`<div class="sh">${thumb(e)}<div class="grow"><input id="title" value="${esc(e.title)}"></div><button id="bpcopy">${ic('copy')}</button><button id="bpdel">${ic('trash')}</button><button data-close>${ic('x')}</button></div><div class="tabs">${['general','movement','logic'].map(t=>`<button data-tab="${t}" class="${t==tab?'on':''}">${t}</button>`).join('')}</div><div class="body">${h}</div>`}
function sheetTools(){const sp=SP(),ck=sp.clock||={tempo:120,beatsPerBar:4,stepsPerBeat:4},b=sp.backgroundColor;let h='';
if(tab=='deck')h=`<div class="sec"><div class="row"><span class="grow">Variables</span><button class="sq" id="addgv" ${noVars?'disabled':''}>+</button></div>${noVars?'<p class="mut">Not downloaded for this deck. Run "hal ok" on it, then reload.</p>':varRows(G,'global','initialValue')}<p class="mut">Variables are shared between all cards in a deck.</p></div>`;
if(tab=='layout')h=`<div class="sec"><div class="row"><label>Background</label><input type="color" id="bg" value="#${[b.r,b.g,b.b].map(v=>Math.round(v*255).toString(16).padStart(2,'0')).join('')}"></div><div class="row"><label>Snap to grid</label><input type="checkbox" id="snap" style="width:24px" ${grid.on?'checked':''}></div><div class="row"><label>Show grid</label><input type="checkbox" id="showgrid" style="width:24px" ${grid.show?'checked':''}></div><div class="row"><label>Grid size</label><input id="gridsize" value="${grid.size}"></div><p class="mut">Font: ${esc(fontState)} · rendering as ${esc(getComputedStyle(document.body).fontFamily.split(',')[0])}</p><p class="mut">Moving snaps an edge or the centre to the grid, resizing snaps sizes and edges, rotating snaps to 15°.</p></div>`;
if(tab=='clock')h=`<div class="sec">${Object.keys(ck).filter(k=>typeof ck[k]=='number').map(k=>`<div class="row"><label>${esc(k.replace(/([A-Z])/g,' $1').toLowerCase())}</label><input data-clock="${esc(k)}" value="${ck[k]}"></div>`).join('')}</div>`;
return`<div class="sh"><button data-close>${ic('x')}</button><b>Tools</b><span style="width:28px"></span></div><div class="tabs">${['deck','layout','clock'].map(t=>`<button data-tab="${t}" class="${t==tab?'on':''}">${t}</button>`).join('')}</div><div class="body">${h}</div>`}
const lib=()=>`<div class="sh"><b>Library</b><button data-close>${ic('x')}</button></div><div class="body">${[['empty','hatch','Empty blueprint','Actor with no artwork or behavior'],['text','text','Text','Actor that displays text']].map(([k,i,t,d])=>`<button class="lib" data-new="${k}">${ic(i)}<span><b>${t}</b><br>${d}</span></button>`).join('')}</div>`;
function draw(){const el=$('#sheet'),was=!el.hidden;if(sheet=='bp'&&!isBp(L()[cur]))sheet='';el.hidden=!sheet;if(!sheet)return;const y=el.querySelector('.body')?.scrollTop||0;const key=JSON.stringify([sheet,tab,cur]),fade=crossfade(el,was&&el.dataset.k!=key);el.dataset.k=key;el.innerHTML=sheet=='bp'?sheetBp():sheet=='tools'?sheetTools():lib();const b=el.querySelector('.body');b.scrollTop=y;if(sheet=='bp')art();fade()}
function all(){chrome();draw();render();bar()}
function open_(s,t){sheet=s;tab=t;taDirty=false;draw();const b=$('#sheet .body');if(b)b.scrollTop=0}
let stripDrag=0;
$('#strip').onclick=e=>{const b=e.target.closest('button');if(!b||stripDrag)return;if(b.id=='plus')return open_('lib');const i=b.dataset.bp;cur=i;sel=-1;all()};
$('#strip').oncontextmenu=e=>e.preventDefault();
$('#strip').onpointerdown=e=>{const b=e.target.closest('button[data-bp]');if(!b||(e.pointerType=='mouse'&&e.button))return;const id=b.dataset.bp,x0=e.clientX,y0=e.clientY;let gh=null;
const mv=ev=>{if(!gh){const dx=ev.clientX-x0,dy=ev.clientY-y0;if(Math.abs(dy)<10||Math.abs(dy)<Math.abs(dx))return;gh=document.createElement('div');gh.className='ghost';gh.innerHTML=b.innerHTML;document.body.appendChild(gh);stripDrag=1}
gh.style.left=ev.clientX-27+'px';gh.style.top=ev.clientY-27+'px'};
const up=ev=>{removeEventListener('pointermove',mv);removeEventListener('pointerup',up);removeEventListener('pointercancel',up);
if(gh){gh.remove();if(ev.type=='pointerup'){const r=cv.getBoundingClientRect(),x=ev.clientX-r.left,y=ev.clientY-r.top;if(x>=0&&y>=0&&x<=r.width&&y<=r.height){const w=toW(x,y);cur=id;add(id,w.x,w.y);commit();all()}}setTimeout(()=>stripDrag=0)}};
addEventListener('pointermove',mv);addEventListener('pointerup',up);addEventListener('pointercancel',up)};
$('#actor').onclick=e=>{if(e.target.id=='edit'){cur=A()[sel]?.parentEntryId??cur;open_('bp','general')}};
$('#mv').onclick=()=>{mode='move';all()};$('#tf').onclick=()=>{mode='tf';all()};
$('#dup').onclick=()=>{const n=structuredClone(A()[sel]);n.actorId=nextId();own(n).x=R(bodyOf(A()[sel]).x+.5,3);A().push(n);sel=A().length-1;commit();all()};
$('#del').onclick=()=>{A().splice(sel,1);sel=-1;commit();all()};
$('#front').onclick=()=>{A().push(...A().splice(sel,1));sel=A().length-1;commit();all()};
$('#back').onclick=()=>{A().unshift(...A().splice(sel,1));sel=0;commit();all()};
const tst={open(){$('#tfr').src='/engine/play?live=1';$('#tst').hidden=false},close(){$('#tst').hidden=true;$('#tfr').src='about:blank'}};
$('#play').onclick=()=>tst.open();$('#tstx').onclick=()=>tst.close();
addEventListener('message',e=>{const f=$('#tfr');if(e.origin===location.origin&&e.source===f.contentWindow&&e.data&&e.data.hal=='ready'){const w=e.source,go=sc=>w.postMessage({hal:'scene',scene:sc,variables:noVars?[]:G,cardId},location.origin);fetch('/api/hph-play',{method:'POST',headers:{'X-Hal-Editor':'1'},body:JSON.stringify(S)}).then(r=>r.ok?r.json():S).then(go,()=>go(S))}});
$('#gear').onclick=()=>open_('tools','deck');$('#undo').onclick=()=>step(-1);$('#redo').onclick=()=>step(1);
const sh=$('#sheet');
sh.onclick=e=>{const t=e.target.closest('button');if(!t)return;const d=t.dataset,c=L()[cur]?.actorBlueprint.components;
if('close'in d){sheet='';taDirty=false}else if(d.tab){tab=d.tab;taDirty=false;draw();return}
else if(d.new){newBp(d.new=='text');sheet=''}
else if(d.seg=='play')c.Drawing2.playMode=d.v;
else if(d.seg=='motion'){const cur2=c.Moving?'Moving':c.RotatingMotion?'RotatingMotion':'';if(cur2==d.v)return;delete c.Moving;delete c.RotatingMotion;if(d.v)c[d.v]=structuredClone(MOVE[d.v])}
else if(d.re){if(!RE.click(t,c))return}
else if(d.rm)delete c[d.rm];
else if(t.id=='addlv')(c.LocalVariables||={localVariables:[],undoRedoCount:0,disabled:false}).localVariables.push({name:'var'+(c.LocalVariables.localVariables.length+1),value:0});
else if(t.id=='addgv')G.push({id:U(),name:'variable'+(G.length+1),initialValue:0,lifetime:'deck',value:0});
else if(d.vdel)(d.vdel=='global'?G:c.LocalVariables.localVariables).splice(+d.i,1);
else if(t.id=='bpcopy'){const n=structuredClone(L()[cur]);n.entryId=U();n.title+=' copy';L()[n.entryId]=n;cur=n.entryId}
else if(t.id=='bpdel'){if(!confirm('Delete this blueprint and every actor using it?'))return;delete L()[cur];S.snapshot.actors=A().filter(a=>a.parentEntryId!=cur);cur=null;sel=-1;sheet=''}
else if(d.tsel){tagSel=tagSel==cur+'/'+d.tsel?'':cur+'/'+d.tsel;tagAdd='';draw();return}
else if(d.topen){tagSel='';const id=cur;return tagPop(t,c.Tags?.tagsString,n=>{const b=L()[id].actorBlueprint.components,x=(b.Tags||={disabled:false});x.tagsString=tagList((x.tagsString||'')+' '+n).join(' ');commit();all()})}
else if(d.trm){c.Tags.tagsString=tagList(c.Tags.tagsString).filter(x=>x!=d.trm).join(' ');tagSel=''}
else if(d.tg||d.tgadd){tagAdd='';const x=(c.Tags||={disabled:false}),n=d.tg?d.t:tagList($('#tagnew').value)[0];if(!n)return;x.tagsString=d.tg?tagToggle(x.tagsString,n,true):tagList((x.tagsString||'')+' '+n).join(' ')}
else if(t.id=='apply'){try{c[t.dataset.k]=JSON.parse($('#ta').value);taDirty=false}catch(x){return say('Invalid JSON: '+x.message)}}
else return;commit();all()};
sh.oninput=e=>{if(e.target.id=='ta'){taDirty=true;bar()}};
sh.onchange=e=>{const t=e.target,d=t.dataset,c=L()[cur]?.actorBlueprint.components;
if(t.id=='raw'){taDirty=false;$('#rawbox').innerHTML=t.value?`<textarea id="ta" spellcheck="false">${esc(JSON.stringify(c[t.value],null,1))}</textarea><button class="out" id="apply" data-k="${esc(t.value)}">Apply</button>`:'';return}
if(t.id=='ta')return;
if(d.re){const r=RE.change(t,c);commit();chrome();render();if(r)draw();return}
if(t.id=='title'){L()[cur].title=t.value;L()[cur].titleEdited=true}
else if(t.id=='addc'&&t.value)c[t.value]=structuredClone(DEF[t.value]);
else if(d.c){if(d.ty=='boolean')c[d.c][d.f]=t.checked;else if(d.ty=='color'){const[r,g,b]=[1,3,5].map(i=>parseInt(t.value.slice(i,i+2),16)/255);c[d.c][d.f]={a:1,...c[d.c][d.f],r,g,b}}else if(d.ty=='number'){if(t.value===''||isNaN(+t.value))return draw();c[d.c][d.f]=+t.value}else c[d.c][d.f]=t.value}
else if(d.var){const v=(d.var=='global'?G:c.LocalVariables.localVariables)[d.i];delete v.found;v[d.f]=d.f=='name'||d.f=='lifetime'?t.value:pv(t.value);if(d.f=='lifetime'&&'persistent'in v)v.persistent=t.value=='user';if(d.f=='initialValue'&&'value'in v)v.value=v[d.f]}
else if(t.id=='bg'){const b=SP().backgroundColor,h=t.value;['r','g','b'].forEach((k,i)=>b[k]=R(parseInt(h.slice(1+i*2,3+i*2),16)/255,5))}
else if(t.id=='snap'||t.id=='showgrid'||t.id=='gridsize'){if(t.id=='snap')grid.on=t.checked;else if(t.id=='showgrid')grid.show=t.checked;else{const v=+t.value;if(!(v>0))return draw();grid.size=v}saveGrid();bar();render();return}
else if(d.clock){if(isNaN(+t.value))return draw();SP().clock[d.clock]=+t.value}
// no redraw of the sheet here: it would swallow the tap that caused this change
commit();chrome();render();if(t.id=='addc')draw()};
// ---- server ----
async function call(path,opt){const r=await fetch(path,opt),j=await r.json().catch(()=>({}));if(!r.ok)throw new Error(j.error||'HTTP '+r.status);return j}
function load(j){S=j.scene;const s=S.snapshot;s.sceneProperties||={};s.sceneProperties.backgroundColor||={r:.89,g:.9,b:1,a:1};noVars=j.variables===null;G=j.variables||[];for(const id of j.used||[])if(!G.some(v=>v.id==id))G.push({id,name:'unnamed_'+id.slice(0,4),lifetime:'deck',initialValue:0,value:0,found:true});rev=j.rev;vrev=j.vrev;base=state();hist=[base];hi=0;taDirty=false}
async function openCard(id){cardId='';try{load(await call('/api/card?id='+encodeURIComponent(id)));cardId=id;sel=-1;cur=null;sheet='';all();size();fit()}catch(e){say(e.message)}}
$('#card').onchange=e=>{if(dirty()&&!confirm('Discard unsaved changes?')){e.target.value=cardId;return}openCard(e.target.value)};
$('#save').onclick=async()=>{if(saving||!cardId)return;if(taDirty)return say('Press Apply on the JSON first.');saving=true;bar();document.body.inert=true;say('Saving and pushing to Castle…');let note;
try{const j=await call('/api/card?id='+encodeURIComponent(cardId),{method:'POST',headers:{'Content-Type':'application/json','X-Hal-Editor':'1'},body:JSON.stringify({scene:S,variables:noVars?null:G.filter(v=>!v.found),rev,vrev})});load(j);sel=-1;note=j.note}catch(e){note=e.message}
saving=false;document.body.inert=false;all();say(note)};
addEventListener('beforeunload',e=>{if(dirty()){e.preventDefault();e.returnValue=''}});
new ResizeObserver(()=>size()).observe($('#stage'));
(async()=>{try{const d=await call('/api/deck'),s=$('#card');for(const c of d.cards){const o=document.createElement('option');o.value=c.id;o.textContent=c.title||c.id;s.appendChild(o)}if(!d.cards.length)return say('This deck has no cards.');s.value=d.current||d.cards[0].id;openCard(s.value)}catch(e){say(e.message)}})();
// our own picker: every <select> opens this instead of the browser's popup, then fires its usual change event
// fade an overlay out, then drop it (opening stays instant)
function fadeRm(el){el.style.pointerEvents='none';el.animate({opacity:0},{duration:150,fill:'forwards'}).onfinish=()=>el.remove()}
function picker(el){document.getElementById('pk')?.remove();const p=document.createElement('div');p.id='pk';
p.innerHTML='<div class="pkl">'+[...el.options].map((o,i)=>`<button data-i="${i}" class="${i==el.selectedIndex?'on':''}"><span>${esc(o.textContent)}</span>${i==el.selectedIndex?ic('check','s'):''}</button>`).join('')+'</div>';
p.onclick=e=>{const b=e.target.closest('button');if(!b&&e.target!=p)return;fadeRm(p);if(b&&+b.dataset.i!=el.selectedIndex){el.selectedIndex=+b.dataset.i;el.dispatchEvent(new Event('change',{bubbles:true}))}};
document.body.appendChild(p);p.querySelector('.on')?.scrollIntoView({block:'center'})}
for(const type of['mousedown','click','keydown'])document.addEventListener(type,e=>{const s=e.target.closest?.('select');if(!s||(type=='keydown'&&e.key!='Enter'&&e.key!=' '))return;e.preventDefault();if(type!='mousedown'&&!s.disabled){s.blur();picker(s)}},true);
// drag the top of any bottom menu (its buttons too) to resize it, within limits
document.addEventListener('pointerdown',ev=>{const m=ev.target.closest?.('#sheet,#re');if(!m||ev.target.closest('input,select,textarea'))return;const r=m.getBoundingClientRect(),grip=ev.target.closest('.sh,.rh,.tabs');if(!grip&&(ev.target.closest('button,a')||ev.clientY-r.top>56))return;
const y0=ev.clientY,top=parseFloat(getComputedStyle($('header')).paddingTop)||0,max=innerHeight-top-8,min=Math.min(max,Math.max(200,innerHeight*.3));let moved=false;
const mv=e=>{if(!moved&&Math.abs(e.clientY-y0)<8)return;moved=true;m.style.height=Math.round(Math.max(min,Math.min(max,r.height+y0-e.clientY)))+'px'};
const up=()=>{removeEventListener('pointermove',mv);removeEventListener('pointerup',up);removeEventListener('pointercancel',up);if(!moved)return;
const eat=e=>{e.stopPropagation();e.preventDefault()};addEventListener('click',eat,{capture:true,once:true});setTimeout(()=>removeEventListener('click',eat,{capture:true}),50);
if(m.getBoundingClientRect().height>max*.9)m.style.height=max+'px'};
addEventListener('pointermove',mv);addEventListener('pointerup',up);addEventListener('pointercancel',up)});
// fullscreen locked to portrait; tap again to leave (leaving also releases the lock)
$('#full').onclick=async()=>{try{if(document.fullscreenElement)return await document.exitFullscreen();await document.documentElement.requestFullscreen({navigationUI:'hide'});await screen.orientation.lock('portrait')}catch(e){say(e.message)}};
// ---- tags: tap existing ones; typing is only for a brand new tag
const tagList=s=>[...new Set(String(s??'').split(/\s+/).map(t=>t.replace(/^#/,'')).filter(Boolean))];
function allTags(){const o=[];JSON.stringify(L(),(k,v)=>{if((k=='tag'||k=='tagsString')&&typeof v=='string')o.push(...tagList(v));return v});return[...new Set(o)].sort()}
const tagBtns=(v,attr)=>{const on=tagList(v);return'<div class="tags">'+[...new Set([...on,...allTags()])].map(t=>`<button class="chip ${on.includes(t)?'on':''}" ${attr} data-t="${esc(t)}">#${esc(t)}</button>`).join('')+'</div>'};
const tagToggle=(v,t,multi)=>{const on=tagList(v);return on.includes(t)?on.filter(x=>x!=t).join(' '):multi?[...on,t].join(' '):t};
let tagSel='',tagAdd='';
function tagSec(v){const on=tagList(v),rest=allTags().filter(t=>!on.includes(t));
 return'<div class="tags">'+on.map(t=>{const s=tagSel==cur+'/'+t;return`<span class="tw"><button class="chip tg ${s?'sel':''}" data-tsel="${esc(t)}"># ${esc(t)}</button>${s?`<button class="chip trm" data-trm="${esc(t)}">${ic('trash','s')} Remove <b>${esc(t)}</b></button>`:''}</span>`}).join('')+'<button class="chip soft" data-topen="1">Add tag</button></div>'
 }
function tagPop(anchor,current,pick){const have=tagList(current),p=document.createElement('div');p.id='tpk';anchor.classList.add('sel');
p.innerHTML='<div class="tpb"><input placeholder="Add or filter..." autocomplete="off"><div class="tpl"></div></div>';document.body.appendChild(p);
const box=p.firstChild,inp=box.firstChild,list=box.lastChild,close=()=>{fadeRm(p);anchor.classList.remove('sel')},take=n=>{close();pick(n)};
const fill=()=>{const q=tagList(inp.value)[0]||'',rows=allTags().filter(t=>!have.includes(t)&&t.toLowerCase().includes(q.toLowerCase()));
 list.innerHTML=(q&&!rows.includes(q)&&!have.includes(q)?`<button data-t="${esc(q)}">Add <b>${esc(q)}</b></button>`:'')+rows.map(t=>`<button data-t="${esc(t)}">${esc(t)}</button>`).join('')};
inp.oninput=fill;inp.onkeydown=e=>{if(e.key=='Enter'){const n=tagList(inp.value)[0];if(n)take(n)}};
p.onclick=e=>{if(e.target==p)return close();const b=e.target.closest('button');if(b)take(b.dataset.t)};
fill();const r=anchor.getBoundingClientRect(),w=box.offsetWidth;box.style.left=Math.max(8,Math.min(r.left-70,innerWidth-w-8))+'px';box.style.top=Math.max(8,r.top-box.offsetHeight-8)+'px'}
