const RE=(()=>{  // Castle-style rule editor: a rule is a sentence of chips in a bottom sheet; same rule JSON underneath
let C,clip=null,ri=null,pend=null,view=null,pop=null;  // ri: open rule index; pend: new rule still waiting for its first response
const isN=v=>v&&typeof v=='object'&&typeof v.name=='string';
const vars=()=>[...(G||[]).map(v=>[v.id,v.name]),...(C?.LocalVariables?.localVariables||[]).map(v=>[v.id??v.variableId,v.name])].filter(([i])=>i);
const fv=()=>vars()[0]?.[0]||'',fb=()=>bps()[0]?.[0]||'';
const vscope=id=>(G||[]).some(v=>v.id==id)?'global':'actor';  // saved decks reference a variable as {actorRef,id,scope}
const vref=id=>{id=id??fv();return{actorRef:{kind:'self',tag:''},id,scope:vscope(id)}};
const mk=(name,params,b=16)=>({name,params,behaviorId:b});
// what a fresh node starts with. Owner behaviorIds and param shapes below were checked against the app bundle and ~40 saved decks.
const TP={collide:[1,()=>({tag:''})],tap:[1,()=>({})],press:[1,()=>({})],'touch down':[1,()=>({})],'touch up':[1,()=>({})],'drag start':[15,()=>({})],'drag stop':[15,()=>({})],
 sling:[14,()=>({})],'analog stick begins':[21,()=>({})],'analog stick ends':[21,()=>({})],create:[16,()=>({})],destroy:[16,()=>({})],
 'gain tag':[17,()=>({tag:''})],'lose tag':[17,()=>({tag:''})],'variable changes':[16,()=>({variableId:vref()})],'variable reaches value':[16,()=>({variableId:vref(),comparison:'equal',value:0})],
 'velocity changes':[7,()=>({})],'stops moving':[7,()=>({})],'enter camera viewport':[1,()=>({})],'exit camera viewport':[1,()=>({})],
 'animation loop':[20,()=>({})],'animation end':[20,()=>({})],'animation frame changes':[20,()=>({})]};
const RP={'set behavior property':()=>({behaviorId:1,propertyName:'x',value:0,relative:false}),'change variable':()=>({variableId:fv(),changeBy:1}),'set variable':()=>({variableId:vref(),setToValue:0,relative:false}),
 create:()=>({entryId:fb(),coordinateSystem:'relative position',xOffset:0,yOffset:0,depth:'in front of all actors',action:'none'}),destroy:()=>({}),wait:()=>({duration:1,intervalType:'second',quantize:true}),'enable behavior':()=>({behaviorId:1}),'disable behavior':()=>({behaviorId:1}),'restart scene':()=>({}),
 note:()=>({note:''}),'stop repeating':()=>({}),'stop all sound':()=>({}),'play sound':()=>({type:'library',playbackRate:1,amplitude:1,pan:0,recordingUrl:'',uploadUrl:'',category:'random',seed:1337,mutationSeed:0,mutationAmount:5,midiNote:60,waveform:'square',attack:0,release:0.4,wait:false}),'add tag':()=>({tag:''}),'remove tag':()=>({tag:''}),'move to front':()=>({}),'move to back':()=>({}),
 'move toward own angle':()=>({speed:0}),'move toward actor':()=>({speed:0,tag:''}),'face direction of motion':()=>({lerp:0.1}),'follow with camera':()=>({}),'hide text':()=>({}),
 'set random seed':()=>({seed:0}),'reset all variables':()=>({}),'vibrate device':()=>({style:'medium'}),
 // text and visibility
 'create text':()=>({content:'',foregroundColor:{r:0.14117,g:0.13333,b:0.20392,a:1},backgroundColor:{r:0.89019,g:0.90196,b:1,a:1},colorsAreCustomized:false,action:'dismiss'}),
 show:()=>({}),hide:()=>({}),'set layer visible':()=>({layer:1,visible:true}),
 // variables, counters, tickers
 'reset variable':()=>({variableId:vref()}),'set counter':()=>({setToValue:0,relative:false}),'modify ticker':()=>({variableId:vref(),byValue:1}),'reset ticker':()=>({variableId:vref()}),
 // leaderboards: variableId is a plain id string here (the app's fixLeaderboardVariableIds flattens {id} to the id)
 'save variable to leaderboard':()=>({variableId:fv()}),'save variable to scoped leaderboard':()=>({variableId:fv(),scope:'global'}),
 'show leaderboard':()=>({variableId:fv(),type:'high',label:''}),'show scoped leaderboard':()=>({variableId:fv(),type:'high',label:'',scope:'global'}),
 // player and cards
 'send player to card':()=>({card:{}}),'send player to last update card':()=>({}),'send message to party':()=>({message:''}),'share text':()=>({message:''}),'set shared ownership':()=>({control:'session'})};
// NOTE: 'set counter' is registered on the engine's CounterBehavior; no saved deck uses it, so its owner id is UNVERIFIED (16 assumed).
Object.assign(RP,{'act on':()=>({relation:'all',tag:''}),'act on closest':()=>({relation:'all',tag:''}),'act on other':()=>({}),'play song':()=>({loop:false,quantize:false}),'stop song':()=>({}),'stop track':()=>({trackIndex:0}),'mute track':()=>({trackIndex:0}),'unmute track':()=>({trackIndex:0}),'set clock tempo':()=>({tempo:120})});
const RO={'set counter':18,show:19,hide:19,'set layer visible':20,'set shared ownership':31,'play song':22,'stop song':22,'stop track':22,'mute track':22,'unmute track':22,'add tag':17,'remove tag':17,'move toward own angle':7,'move toward actor':7,'face direction of motion':1};  // responses not owned by Rules (16)
const CP={'variable meets condition':()=>({variableId:vref(),comparison:'equal',value:0}),'expression meets condition':()=>({comparison:'equal',lhs:0,rhs:0}),
 'has tag':()=>({tag:''}),'is colliding':()=>({tag:''}),'is in camera viewport':()=>({}),'coin flip':()=>({probability:0.5}),exists:()=>({actor:{kind:'self',tag:''}})};
Object.assign(CP,{'counter meets condition':()=>({comparison:'equal',value:0}),'animation frame meets condition':()=>({comparison:'equal',frame:1}),'is layer visible':()=>({layer:1}),'does not have tag':()=>({tag:''}),'is in screen':()=>({screenType:'feed'}),'shared actor created by player':()=>({})});
const CO={'counter meets condition':18,'animation frame meets condition':20,'is layer visible':20,'does not have tag':17,'shared actor created by player':31,'has tag':17,'is colliding':1,'is in camera viewport':1};
const CMPN=['equal','not equal','greater than','greater or equal','less than','less or equal'];
const CMPT={equal:'equals','not equal':'does not equal','greater than':'is greater than','greater or equal':'is greater than or equal to','less than':'is less than','less or equal':'is less than or equal to'};
Object.assign(TP,{'counter changes':[18,()=>({})],'counter reaches value':[18,()=>({comparison:'equal',value:0})]});
const newT=n=>mk(n,TP[n][1](),TP[n][0]),newR=n=>mk(n,RP[n](),RO[n]??16),newC=n=>mk(n,CP[n](),CO[n]??16);
// a node's place is a path like "2.response.params.nextResponse"; the first part is a rule index, or "p" for the new rule not yet added
const rs=()=>(C.Rules||={rules:[],disabled:false}).rules;
const cur=()=>pend||(ri!=null?rs()[ri]:null);
const loc=p=>{const k=p.split('.'),last=k.pop();let o=k[0]=='p'?pend:rs()[k[0]];for(const x of k.slice(1))o=o[x];return[o,last]};
const at=p=>{try{const[o,k]=loc(p);return o[k]}catch(e){}};
const tail=n=>{while(isN(n.params?.nextResponse))n=n.params.nextResponse;return n};
const nextIdx=a=>String(Math.max(42,...a.map(r=>+r.index||0))+1);
function wrap(n,kind){const q=n.params||={},nx=q.nextResponse||null;delete q.nextResponse;
 const p=kind=='if'?{condition:newC('variable meets condition'),then:n}:kind=='act on'?{tag:'',body:n}:kind=='repeat'?{count:1,body:n}:{intervalType:'second',interval:0.01666,body:n};
 const w=mk(kind,p);if(nx)w.params.nextResponse=nx;return w}
function remove(par,k,n){const q=n.params||{},nx=q.nextResponse||null;let rep=nx;
 if(isN(q.body)&&!isN(q.then)&&!isN(q.else)){rep=q.body;if(nx)(tail(rep).params||={}).nextResponse=nx}  // taking a wrapper away keeps what was inside it
 else if((isN(q.then)||isN(q.else))&&!confirm('Remove this "if" and both of its branches?'))return;
 if(rep)par[k]=rep;
 else if(['nextResponse','response','then','else','body'].includes(k))delete par[k];  // an emptied slot shows its add button again
 else say('This slot needs an action.')}
// ---- words ----
const lab=k=>k.replace(/([A-Z])/g,' $1').toLowerCase();
const human=s=>{s=String(s).replace(/([A-Z])/g,' $1').toLowerCase();return s[0].toUpperCase()+s.slice(1)};
const TL={collide:'this collides',tap:'this is tapped',press:'this is pressed','touch down':'a touch begins on this','touch up':'a touch ends on this','drag start':'a drag starts on this','drag stop':'a drag stops on this',sling:'this is slung','analog stick begins':'analog stick input begins','analog stick ends':'analog stick input ends',create:'this is created',destroy:'this is destroyed','gain tag':'this gains','lose tag':'this loses','variable changes':'variable changes','variable reaches value':'variable','velocity changes':'x or y velocity changes','stops moving':'this stops moving','enter camera viewport':'this enters the camera viewport','exit camera viewport':'this exits the camera viewport','animation loop':'the animation loops','animation end':'the animation ends','animation frame changes':'the animation frame changes'};
const TK={collide:'When this collides with another actor','variable changes':'When a variable changes','variable reaches value':'When a variable reaches a value','gain tag':'When this gains a tag','lose tag':'When this loses a tag'};
const RL={create:'Create',destroy:'Destroy this actor','hide text':'Hide all text boxes','restart scene':'Restart this card','add tag':'Add tags','remove tag':'Remove tags','move to front':'Move this actor to the front','move to back':'Move this actor to the back','set variable':'Modify variable','change variable':'Adjust variable','reset all variables':'Reset all variables','set random seed':'Set random seed','set behavior property':'Modify','enable behavior':'Enable behavior','disable behavior':'Disable behavior',wait:'Wait','stop repeating':'Stop repeating','stop all sound':'Stop all sound','play sound':'Play sound','vibrate device':'Vibrate the device','move toward own angle':'Move toward my own angle','move toward actor':'Move toward an actor','face direction of motion':'Face direction of motion','follow with camera':'Follow this with the camera',note:'Note',if:'If',repeat:'Repeat','infinite repeat':'Repeat every','act on':'Tell actors','act on closest':'Tell the closest actor','act on other':'Tell the colliding actor to perform'};
const RK={'play sound':'Play a sound or your own audio file',create:'Create a new actor from blueprint','add tag':'Add tags to this actor','remove tag':'Remove tags from this actor','set variable':'Modify a variable','change variable':'Adjust a variable by an amount','set behavior property':'Modify a behavior property',note:'Add a note to this rule',wait:'Wait for some time','move toward own angle':'Move toward my own angle'};
Object.assign(RL,{'create text':'Create text box',show:'Show this text',hide:'Hide this text','set layer visible':'Set artwork layer visibility','reset variable':'Reset variable','set counter':"Set this actor's counter",'modify ticker':'Modify ticker','reset ticker':'Reset ticker',
 'save variable to leaderboard':'Save variable to leaderboard','save variable to scoped leaderboard':'Save variable to scoped leaderboard','show leaderboard':'Show leaderboard','show scoped leaderboard':'Show scoped leaderboard',
 'send player to card':'Send player to card','send player to last update card':'Send player to latest update card','send message to party':'Send message to the party','share text':'Offer to share text','set shared ownership':'Set shared ownership'});
Object.assign(RK,{'create text':'Create a text box',show:'Show this text',hide:'Hide this text','set layer visible':'Show or hide an artwork layer','reset variable':'Reset a variable to its initial value','set counter':"Set this actor's counter",'modify ticker':'Modify the value of a ticker','reset ticker':'Reset a ticker to its initial value',
 'save variable to leaderboard':'Save a variable to the leaderboard','save variable to scoped leaderboard':'Save a variable to a user or deck leaderboard','show leaderboard':'Show the leaderboard','show scoped leaderboard':'Show a user or deck leaderboard',
 'send player to card':'Send player to a different card','send player to last update card':'Send player to the most recent update card','send message to party':'Send a message to the party','share text':'Offer to share text','set shared ownership':'Change who controls a shared actor'});
const CL={'variable meets condition':'variable','expression meets condition':'expression','has tag':'this has','is colliding':'this is colliding with','is in camera viewport':'this is in the camera viewport','coin flip':'a coin flip shows heads with probability',exists:'this actor exists'};
const CK={'variable meets condition':'A variable meets a condition','expression meets condition':'An expression meets a condition','has tag':'This has a tag','is colliding':'This is colliding with a tag','is in camera viewport':'This is in the camera viewport','coin flip':'A coin flip','exists':'An actor exists'};
const TC={General:['collide','create','destroy'],Controls:['tap','press','touch down','touch up','drag start','drag stop','sling','analog stick begins','analog stick ends'],Variables:['variable changes','variable reaches value'],Tags:['gain tag','lose tag'],Motion:['velocity changes','stops moving'],Camera:['enter camera viewport','exit camera viewport'],Animation:['animation loop','animation end','animation frame changes'],Counters:['counter changes','counter reaches value']};
const RC2={General:['create','destroy','restart scene','add tag','remove tag'],Text:['create text','hide text','show','hide'],Visibility:['set layer visible'],Order:['move to front','move to back'],Variables:['set variable','change variable','reset variable','reset all variables','set random seed'],Counters:['set counter','modify ticker','reset ticker'],Leaderboards:['save variable to leaderboard','save variable to scoped leaderboard','show leaderboard','show scoped leaderboard'],Cards:['send player to card','send player to last update card'],Party:['send message to party','share text','set shared ownership'],Behavior:['set behavior property','enable behavior','disable behavior'],Actors:['act on','act on closest','act on other'],Music:['play song','stop song','stop track','mute track','unmute track','set clock tempo'],Motion:['move toward own angle','move toward actor','face direction of motion','follow with camera'],Time:['wait','stop repeating'],Sound:['play sound','stop all sound','vibrate device'],Meta:['note']};
const CC={General:['variable meets condition','expression meets condition','coin flip','exists'],Tags:['has tag','does not have tag'],Position:['is colliding','is in camera viewport'],Other:['counter meets condition','animation frame meets condition','is layer visible','is in screen','shared actor created by player']};
Object.assign(TL,{'counter changes':'the counter changes','counter reaches value':'the counter'});
Object.assign(RL,{'play song':'Play song','stop song':'Stop song','stop track':'Stop track','mute track':'Mute track','unmute track':'Unmute track','set clock tempo':'Set clock tempo'});
Object.assign(CL,{'counter meets condition':'counter','animation frame meets condition':'animation frame','is layer visible':'layer is visible','does not have tag':'this does not have','is in screen':'this is shown','shared actor created by player':'created by a player'});
Object.assign(CK,{'counter meets condition':'The counter meets a condition','animation frame meets condition':'The animation frame meets a condition','is layer visible':'An artwork layer is visible','does not have tag':'This does not have a tag','is in screen':'This is in the editor or feed','shared actor created by player':'A player created this shared actor'});
const pk=(kind,n)=>kind=='trg'?TK[n]||'When '+(TL[n]||n):kind=='cnd'?CK[n]||CL[n]||human(n):RK[n]||RL[n]||human(n);
const HID=new Set(['quantize']);
const PFX={byValue:'by',layer:'layer',message:'message',label:'label',control:'control',scope:'scope',tag:'tag',speed:'speed',lerp:'turn',seed:'seed',duration:'for',coordinateSystem:'at',depth:'depth',action:'on tap',relation:'relation',angle:'angle',distance:'distance',xAbsolute:'x',yAbsolute:'y',probability:'probability',type:'sorted by',dailyScopeTimezone:'in',customScope:'scope key',trackIndex:'on',tempo:'to',screenType:'',card:'',value:'value',setToValue:'to',changeBy:'by',xOffset:'x',yOffset:'y',frame:'frame',style:'style'};
const pfx=(n,k)=>k=='action'&&n.name=='create'?'then':n.name=='collide'&&k=='tag'?'with tag':(n.name=='add tag'||n.name=='remove tag')&&k=='tag'?'':n.name=='set behavior property'&&k=='value'?'to':n.name.startsWith('act on')&&k=='tag'?'with tag':PFX[k]||'';
const sfx=(n,k)=>k=='count'?'times':n.name.startsWith('act on')&&k=='tag'&&n.name!='act on other'?'to perform':'';
function show(n,k,v){
 if(typeof v=='boolean')return lab(k)+': '+(v?'yes':'no');
 const o=picks(n,k)?.find(x=>x[0]===v);if(o)return o[1];
 if(k=='card')return[...document.querySelectorAll('#card option')].find(o=>o.value==v?.cardId)?.textContent||'(choose card)';
 if(k=='content'&&v==='')return'write the text';
 if(k=='dailyScopeTimezone'&&v==='')return'default timezone';
 if(k=='variableId')return RULES.vname(v);
 if(k=='entryId')return(bps().find(([i])=>i==v)||[])[1]?.title||'(blueprint)';
 if(k=='comparison')return CMPT[v]||v;
 if(k=='intervalType')return v=='second'?'seconds':v;
 if(k=='behaviorId')return RULES.beh(v,n.params?.propertyName);
 if(k=='propertyName')return RULES.pl(v);
 if(k=='tag'){const ts=String(v??'').split(/\s+/).filter(Boolean).map(t=>'#'+t.replace(/^#/,'')).join(' ');return ts||(n.name=='add tag'||n.name=='remove tag'?'select tag':'any tag')}
 if(k=='note'&&v==='')return'write a note';
 if(typeof v=='string')return v===''?'""':v;
 if(v&&typeof v=='object'&&'kind'in v)return v.kind+(v.tag?' #'+v.tag:'');
 return RULES.ex(v)}
// ---- drawing ----
const chip=(t,a,c='')=>`<button class="chip ${c}" ${a}>${esc(t)}</button>`;
const ghost=(m,p,t)=>`<div class="gh"><button class="chip soft" data-a="padd" data-m="${m}" data-p="${p}">${t||'Add response'}</button></div>`;
// one node as chips: its own name (taps open the picker or action menu), then its parameters
// property and variable changes get Castle's card: target on top, value with expression/-/+, then "relative"
const CARD={'set behavior property':['propertyName','value'],'set variable':['variableId','setToValue'],'change variable':['variableId','changeBy']};
function pcard(p,n){const q=n.params||{},[tk,vk]=CARD[n.name],v=q[vk]??0,at=k=>`data-p="${p}" data-k="${k}"`;
 const head=Object.keys(q).filter(k=>![tk,vk,'relative','nextResponse'].includes(k)&&!HID.has(k)).map(k=>chip(show(n,k,q[k]),`data-a="pc" ${at(k)}`)).join('');
 const val=typeof v=='number'?`<input class="pin" inputmode="decimal" data-num ${at(vk)} value="${v}"><button class="rnd" data-a="step" data-d="-1" ${at(vk)}>−</button><button class="rnd" data-a="step" data-d="1" ${at(vk)}>+</button>`
  :`<button class="pex" data-a="${typeof v=='object'?'expr':'pc'}" ${at(vk)}>${esc(String(show(n,vk,v)))}</button>`;
 return head+(n.name=='set behavior property'?'<span class="tx">property</span>':'')+`<div class="pcard"><button class="pt" data-a="pc" ${at(tk)}>${esc(String(show(n,tk,q[tk])))}</button>`
  +`<div class="pv2"><button class="rnd" data-a="expr" ${at(vk)} aria-label="Expression"><svg viewBox="0 0 24 24" width="20" height="20" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round"><path d="M9 3h6M10 3v6l-5 9a2 2 0 0 0 2 3h10a2 2 0 0 0 2-3l-5-9V3M7.5 15h9"/></svg></button>${val}</div>`
  +(n.name=='change variable'?'':`<button class="prel" data-a="pc" ${at('relative')}>Relative to current value<span class="pbox">${q.relative?ic('check','s'):''}</span></button>`)+'</div>'}
// play sound: Castle's inline layout
let sndNode=null;
const SFX=[['pickup','M12 3a9 9 0 019 9H3a9 9 0 019-9zM12 12v7a2 2 0 004 0'],['laser','M3 12h4l3-8 4 16 3-8h4'],['explosion','M12 3v4M12 17v4M3 12h4M17 12h4M6 6l3 3M15 15l3 3M18 6l-3 3M9 15l-3 3'],['powerup','M8 12a4 4 0 100 8 4 4 0 000-8zM11 13l9-9M16 8l3 3'],['hit','M12 3l8 3v6c0 5-4 8-8 9-4-1-8-4-8-9V6z'],['jump','M5 9h12v6a5 5 0 01-5 5h-2a5 5 0 01-5-5zM17 11h1a3 3 0 010 6h-1M8 3v3M12 3v3'],['blip','M20 11l-8 8a5 5 0 01-7-7l9-9a3 3 0 015 5l-9 9a1 1 0 01-2-2l8-8'],['random','M4 10h16v10H4zM3 7h18v3H3zM12 7v13M12 7C8 7 7 3 9 3s3 4 3 4 1-4 3-4 1 4-3 4']];
const svg=d=>`<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="${d}"/></svg>`;
function sndCard(p,n){const q=n.params||{},ty=q.type||'library',u=ty=='library'?q.uploadUrl||'':ty=='sfxr'?'/api/sfx?'+new URLSearchParams({category:q.category||'random',seed:q.seed??1337,mutationSeed:q.mutationSeed??0,mutationAmount:q.mutationAmount??5}):'',id=u.includes('audio.castle.xyz/')?u.split('audio.castle.xyz/')[1].split('.mp3')[0]:'';
 const c=(k,d)=>chip(show(n,k,q[k]??d),`data-a="pc" data-p="${p}" data-k="${k}"`);
 const num=(k,l)=>`<span class="sc"><span><input class="pin" inputmode="numeric" data-num data-p="${p}" data-k="${k}" value="${esc(q[k]??0)}"><button class="chip" data-a="sndroll" data-p="${p}" data-k="${k}" aria-label="New ${l}">↻</button></span><span>${l}</span></span>`;
 const play=`<button class="bigplay" data-a="sndplay" aria-label="Play" ${u?'':'disabled'}>${ic('play')}</button>`;
 let body='';
 if(ty=='sfxr')body=play+`<div class="sr"><div class="sfx">${SFX.map(([k,d])=>`<button class="${(q.category||'random')==k?'on':''}" data-a="sndcat" data-p="${p}" data-t="${k}" aria-label="${k}">${svg(d)}</button>`).join('')}</div><div class="seeds">${num('seed','Coarse')}${num('mutationSeed','Fine')}</div></div><audio preload="none" src="${esc(u)}" data-rate="${+q.playbackRate||1}" data-vol="${+(q.amplitude??1)}"></audio>`;
 else if(ty=='library')body=play+`<button class="chip" data-a="sndpick" data-p="${p}">Choose File</button><input class="pin sid" data-sid data-p="${p}" placeholder="Sound id" value="${esc(id)}"><input type="file" class="sndfile" accept="audio/*,video/*,.mp3,.m4a,.mp4,.aac,.wav,.ogg,.opus,.flac,.webm,.mkv,.mov,.3gp,.amr" hidden>${u?`<audio preload="none" src="${esc(u)}" data-rate="${+q.playbackRate||1}" data-vol="${+(q.amplitude??1)}"></audio>`:''}`;
 return chip(ty=='sfxr'?'generated effect':ty=='library'?'from my files':ty,`data-a="sndsrc" data-p="${p}"`)+'<span class="tx">at volume</span>'+c('amplitude',1)+'<span class="tx">, rate</span>'+c('playbackRate',1)+'<span class="tx">, pan</span>'+c('pan',0)
  +`<div class="snd">${body}${sndMsg&&sndNode===n?`<p class="mut">${esc(sndMsg)}</p>`:''}<button class="prel" data-a="pc" data-p="${p}" data-k="wait">Wait until sound ends<span class="pbox">${q.wait?ic('check','s'):''}</span></button></div>`}
function frag(p,n,kind){const q=n.params||{},nm=n.name;
 const t=kind=='trg'?TL[nm]:kind=='cnd'?CL[nm]:RL[nm];
 let h=chip(t||human(nm),`data-a="${kind=='trg'?'pt':kind=='cnd'?'pn':'menu'}" data-p="${p}"`);
 if(nm=='if'&&isN(q.condition))h+=frag(p+'.params.condition',q.condition,'cnd');
 if(CARD[nm])return h+pcard(p,n);
 if(nm=='play sound')return h+sndCard(p,n);
 const ks=pkeys(n);
 if(nm=='set behavior property'&&!('relative'in q))ks.push('relative');
 for(const k of ks){const v=pval(n,k)??false,f=pfx(n,k),s=sfx(n,k);
  if(isCol(v)){h+=`<span class="tx">${k=='foregroundColor'?'text':k=='backgroundColor'?'background':human(k)}</span><input type="color" class="swatch" data-col data-p="${p}" data-k="${esc(k)}" value="${colHex(v)}">`;continue}
  if(f)h+=`<span class="tx">${f}</span>`;
  h+=chip(show(n,k,v),`data-a="pc" data-p="${p}" data-k="${esc(k)}"`);
  if(s)h+=`<span class="tx">${s}</span>`}
 return h}
function kids(p,n){const q=n.params||{};let o='';
 const sub=(k,l)=>{o+=`<div class="kid">${l?`<div class="kl">${l}</div>`:''}${chain(p+'.params.'+k,q[k])}</div>`};
 if(isN(q.then))sub('then','Then');else if(n.name=='if')o+=ghost('set',p+'.params.then','Add then');
 if(isN(q.else))sub('else','Otherwise');else if(n.name=='if')o+=ghost('else',p,'Add otherwise');
 if(isN(q.body))sub('body','');else if(['act on','act on closest','act on other','repeat','infinite repeat'].includes(n.name)||q.action=='perform response')o+=ghost('set',p+'.params.body');
 for(const k of Object.keys(q))if(isN(q[k])&&!['nextResponse','condition','then','else','body'].includes(k))sub(k,lab(k));
 return o}
function chain(p,n){let o='';
 for(let g=0;isN(n)&&g<80;g++){
  o+=`<div class="rb"><div class="rl2">${frag(p,n,'rsp')}</div>${kids(p,n)}</div>`;
  const nx=n.params?.nextResponse;
  if(!isN(nx)){o+=ghost('after',p);break}
  p+='.params.nextResponse';n=nx}
 return o}
const hdr=(title,left,right)=>`<div class="rh"><button class="ib" data-a="${left}">${ic('x')}</button><b>${title}</b><span class="ra">${right||''}</span></div>`;
function vEdit(){const r=cur(),pre=pend?'p':ri;
 const tg=isN(r.trigger)?`<span class="tx">${r.trigger.name=='press'?'While':'When'}</span>${frag(pre+'.trigger',r.trigger,'trg')}`:'';
 const rp=isN(r.response)?chain(pre+'.response',r.response):ghost('set',pre+'.response','Select response');
 const mv=pend?'':`<div class="gh mv">${ri>0?'<button class="chip soft" data-a="rup">Move up</button>':''}${ri<rs().length-1?'<button class="chip soft" data-a="rdn">Move down</button>':''}</div>`;
 return hdr('EDIT RULE','close',pend?'':`<button class="txb2" data-a="rcopy">Copy</button><button class="ib" data-a="rdel">${ic('trash')}</button>`)
  +`<div class="rbody"><div class="rw">${tg}</div><div class="rdv"><span>${ic('down')}</span></div>${rp}${mv}</div>`}
function list(){const v=view,k=v.kind,m=k=='trg'?TP:k=='cnd'?CP:RP,cats=k=='trg'?TC:k=='cnd'?CC:RC2,q=v.q.trim().toLowerCase();
 const gs=Object.entries(cats),rest=Object.keys(m).filter(n=>!gs.some(([,a])=>a.includes(n)));if(rest.length)gs.push(['Other',rest]);
 let h='';
 for(const[g,a]of gs){const its=a.filter(n=>n in m&&(!q||pk(k,n).toLowerCase().includes(q)||n.includes(q)));if(!its.length)continue;
  const col=!q&&v.col.has(g);
  h+=`<div class="cg"><button class="ch" data-a="cat" data-g="${esc(g)}">${esc(g.toUpperCase())}<span>${ic(col?'chevr':'chevd','s')}</span></button>${col?'':its.map(n=>`<button class="ci" data-a="pick" data-n="${esc(n)}">${esc(pk(k,n))}</button>`).join('')}</div>`}
 return h||'<p class="mut pad">Nothing matches.</p>'}
function vPick(){const t={trg:'trigger',cnd:'condition',rsp:'response'}[view.kind];
 return hdr('SELECT '+t.toUpperCase(),'back')+`<div class="rs"><input id="req" placeholder="Search for a ${t}" value="${esc(view.q)}" autocomplete="off"></div><div class="rbody pk" id="relist">${list()}</div>`}
function vMenu(){const n=at(view.p);if(!isN(n))return'';const q=n.params||{};
 const it=(o,i,t)=>`<button class="mi" data-a="mop" data-o="${o}"><span class="mic">${i}</span>${t}</button>`;
 return hdr('EDIT RESPONSE','back')+`<div class="rbody">`+it('copy',ic('copy'),'Copy')+(clip?.node?it('paste',ic('plus'),'Paste after'):'')+it('before',ic('plus'),'Insert response before')+(isN(q.nextResponse)?it('down',ic('down'),'Move down in order'):'')
  +it('wrap:if',ic('braces'),'Wrap in condition')+it('wrap:act on',ic('tell'),'Wrap in tell')+it('wrap:repeat',ic('repeat'),'Repeat N times')+it('wrap:infinite repeat',ic('timer'),'Repeat every N seconds')
  +(isN(q.then)&&isN(q.else)?it('swap',ic('swap'),'Swap then / otherwise'):'')+it('replace',ic('replace'),'Replace')+it('rm',ic('trash'),'Remove')+'</div>'}
function vText(){const n=at(view.p);if(!isN(n))return'';const v=n.params?.[view.k],s=view.ty=='json'?JSON.stringify(v,null,1):v??'';
 const t=view.ty=='json'?`<textarea id="retx" spellcheck="false">${esc(s)}</textarea>`:`<input id="retx" ${view.ty=='num'?'inputmode="decimal"':''} value="${esc(s)}" autocomplete="off">`;
 return hdr('EDIT '+(view.ty=='num'?'VALUE':view.ty=='json'?'EXPRESSION':'CONTENT'),'back','<button class="txb" data-a="done">Done</button>')
  +`<div class="rbody pad"><div class="mut" style="margin-bottom:8px">${esc(human(view.k))}</div>${t}${view.ty=='num'?'<p class="mut">A number, or an expression as JSON.</p>':''}</div>`}
let sndMsg='';
const sndName=q=>{const u=q.uploadUrl;return q.type=='library'?(u?decodeURIComponent(String(u).split('/').pop()):'choose a sound'):String(q.type||'sound')};
function vTags(){const n=at(view.p);if(!isN(n))return'';return hdr('TAGS','back','<button class="txb" data-a="back">Done</button>')
  +`<div class="rbody pad">${tagBtns(n.params?.[view.k],'data-a="tgt"')}<div class="row"><input class="pin" id="rtagnew" placeholder="New tag"><button class="chip" data-a="tgnew">Add</button></div></div>`}
async function sndUpload(f){if(!f)return;sndMsg='Converting and uploading '+f.name+'...';paint();
 try{const r=await fetch('/api/audio',{method:'POST',headers:{'x-hal-editor':'1','x-filename':encodeURIComponent(f.name)},body:f}),j=await r.json().catch(()=>({}));
  if(!r.ok||!j.url)throw new Error(j.error?.message||'upload failed ('+r.status+')');
  const n=sndNode;if(isN(n)){Object.assign(n.params||={},{type:'library',uploadUrl:j.url,recordingUrl:''});sndMsg='';sync()}else sndMsg=''}
 catch(e){sndMsg='Failed: '+e.message;paint()}}
// ---- expression editor (Castle-style nested sheets) ----
// view = {v:'ex', p, k, st:[keys down into the expression], raw}; every edit is applied live and committed with sync()
const XN={number:'a constant number',variable:'the value of a variable',ticker:'the value of a ticker','behavior property':'the value of a behavior property','art frames':'the number of art frames','repeats finished':'repeats finished',
 '+':'add','-':'subtract','*':'multiply','/':'divide','%':'modulo','^':'power',log:'logarithm','random':'a random number in a range',perlin:'Perlin noise in 2 dimensions',gauss:'a random number with a Gaussian distribution',
 choose:'choose','weighted choose':'weighted choose',min:'minimum',max:'maximum','face feature':'the position of a facial feature','face feature size':'the size of a facial feature',
 time:'the clock',rad:'radians from degrees','actor distance':'the distance to an actor','actor angle':'the angle to an actor','angle of motion':'the angle of motion',speed:'speed',
 'touch x':'touch X','touch y':'touch Y','device tilt x':'device tilt X','device tilt y':'device tilt Y','number of actors':'the number of actors','number of players in session':'the number of players in the session'};
const xname=t=>XN[t]||t;
const XC=[['values',['number','variable','ticker','behavior property','art frames','repeats finished']],
 ['choices',['choose','weighted choose','min','max']],['randomness',['random','perlin','gauss']],
 ['spatial relationships',['actor distance','actor angle','angle of motion','speed','touch x','touch y','face feature','face feature size']],
 ['arithmetic',['+','-','*','/','%','^','log']],
 ['functions',['abs','floor','round','sqrt','clamp','mix','smooth','number of actors','number of players in session']],
 ['trigonometry',['sin','cos','tan','asin','acos','atan','rad']],
 ['time & date',['time','beats elapsed','current beat in bar','current bar','time since last beat','clock tempo','current date']],
 ['music',['note played']],['sensors',['device tilt x','device tilt y']],
 ['player stats',['days played','days since first play','days since last play','days played streak','play count']],['players',['controlling player id','current player id']]];
// [key,label,default]; names marked VERIFIED are from saved decks, the rest are best guesses (see NOTES-expression-editor.md)
const XS={'+':[['lhs','Left',0],['rhs','Right',0]],'-':[['lhs','Left',0],['rhs','Right',0]],'*':[['lhs','Left',1],['rhs','Right',1]],'/':[['lhs','Numerator',1],['rhs','Denominator',1]],
 '%':[['lhs','Dividend',1],['rhs','Divisor',1]],'^':[['lhs','Base',1],['rhs','Exponent',1]],
 random:[['min','Minimum',0],['max','Maximum',1]],choose:[['a','First',0],['b','Second',1]],'weighted choose':[['a','First',0],['b','Second',1],['aWeight','First weight',1],['bWeight','Second weight',1]],
 min:[['lhs','First',0],['rhs','Second',0]],max:[['lhs','First',0],['rhs','Second',0]],gauss:[['mean','Mean',0],['sigma','Spread',1]],perlin:[['x','X',0],['y','Y',0]],
 clamp:[['value','Value',0],['min','Minimum',0],['max','Maximum',1]],mix:[['a','From',0],['b','To',1],['mix','Mix',.5]],smooth:[['value','Value',0],['smoothing','Smoothing',.5]],
 log:[['base','Base',10],['value','Value',1]],abs:[['value','Value',0]],floor:[['value','Value',0]],round:[['value','Value',0]],sqrt:[['value','Value',0]],
 sin:[['value','Angle',0]],cos:[['value','Angle',0]],tan:[['value','Angle',0]],asin:[['value','Value',0]],acos:[['value','Value',0]],atan:[['value','Value',0]],rad:[['value','Degrees',0]]};
const XB=t=>t=='random'?{min:0,max:1,discrete:false}:null;
const xmk=t=>{if(t=='number')return{expressionType:'number',params:{value:0}};
 if(t=='variable'||t=='ticker'){const id=vars()[0]?.[0];return{expressionType:t,params:{variableId:vref(id)}}}
 if(t=='behavior property')return{expressionType:t,params:{actorRef:{kind:'self',tag:''},behaviorId:1,propertyName:'x'}};
 const s=XS[t];return{expressionType:t,params:XB(t)||Object.fromEntries((s||[]).map(([k,,d])=>[k,d]))}};
const xroot=()=>{const n=at(view.p);return isN(n)?n.params?.[view.k]:undefined};
const xget=()=>{let v=xroot();for(const s of view.st)v=v?.params?.[s];return v};
function xset(nv){const n=at(view.p);if(!isN(n))return;const q=n.params||={};
 if(!view.st.length){q[view.k]=nv;return}let o=q[view.k];for(const s of view.st.slice(0,-1))o=o.params[s];(o.params||={})[view.st.at(-1)]=nv}
const xisC=v=>typeof v=='number'||v==null||v?.expressionType=='number';
const xval=v=>typeof v=='number'?v:v?.expressionType=='number'?+v.params?.value||0:0;
const xtype=v=>xisC(v)?'number':v?.expressionType||'?';
function xbtn(a,x,t,c){return`<button class="${c||'chip'}" data-a="${a}" ${x||''}>${t}</button>`}
function xcard(key,label,v){const flask='<button class="rnd" data-a="xo" data-xk="'+esc(key)+'" aria-label="Expression"><svg viewBox="0 0 24 24" width="20" height="20" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round"><path d="M9 3h6M10 3v6l-5 9a2 2 0 0 0 2 3h10a2 2 0 0 0 2-3l-5-9V3M7.5 15h9"/></svg></button>';
 let body;
 if(typeof v=='boolean')body=`<button class="prel" data-a="xtog" data-xk="${esc(key)}">${esc(label)}<span class="pbox">${v?ic('check','s'):''}</span></button>`;
 else if(typeof v=='string')body=`<div class="pv2"><input class="pin" data-xs="${esc(key)}" value="${esc(v)}" autocomplete="off"></div>`;
 else if(xisC(v)&&typeof v!='object'||v?.expressionType=='number')body=`<div class="pv2">${flask}<input class="pin" inputmode="decimal" data-xn="${esc(key)}" value="${xval(v)}"><button class="rnd" data-a="xstep" data-d="-1" data-xk="${esc(key)}">−</button><button class="rnd" data-a="xstep" data-d="1" data-xk="${esc(key)}">+</button></div>`;
 else if(v&&typeof v=='object'&&v.expressionType)body=`<div class="pv2">${flask}<button class="pex" data-a="xo" data-xk="${esc(key)}">${esc(RULES.ex(v))}</button></div>`;
 else body=`<div class="pv2"><span class="mut">${esc(JSON.stringify(v))}</span></div>`;
 return`<div class="pcard"><div class="pt" style="cursor:default">${esc(label)}</div>${body}</div>`}
function vEx(){const v=xget(),d=view.st.length,title=d?'MODIFY NESTED EXPRESSION':'MODIFY '+human(view.k).toUpperCase(),t=xtype(v);
 const head=hdr(title,'xback','<button class="txb" data-a="xback">Done</button>');
 if(view.raw)return head+`<div class="rbody pad"><textarea id="xraw" spellcheck="false">${esc(JSON.stringify(v,null,1))}</textarea><div class="row">${xbtn('xrawok','','Apply')}${xbtn('xrawx','','Cancel')}</div></div>`;
 let cards='';
 if(t=='number')cards=xcard('value','value',xval(v));
 else if(t=='variable'||t=='ticker'){const id=v.params?.variableId?.id??v.params?.variableId;
  cards=`<div class="pcard"><div class="pt" style="cursor:default">${t}</div><div class="pv2"><select id="xvar" class="pin">${vars().map(([i,n])=>`<option value="${esc(i)}"${i==id?' selected':''}>${esc(n)}</option>`).join('')}</select></div></div>`}
 else{const p=v?.params||{},ks=Object.keys(p),sch=(XS[t]||[]).map(a=>a[0]),keys=[...sch.filter(k=>k in p),...ks.filter(k=>!sch.includes(k))].filter(k=>!(t=='behavior property'&&(k=='behaviorId'||k=='propertyName'))),lab=Object.fromEntries((XS[t]||[]).map(a=>[a[0],a[1]]));
  if(t=='behavior property')cards+=`<div class="pad rw"><button class="chip" data-a="xbp" data-k="behaviorId">${esc(RULES.beh(p.behaviorId,p.propertyName))}</button><button class="chip" data-a="xbp" data-k="propertyName">${esc(RULES.pl(p.propertyName))}</button></div>`;
  keys.forEach((k,i)=>{cards+=(i&&i==1&&sch.length==2&&t!='random'?`<div class="xsw"><button class="rnd" data-a="xswap" aria-label="Swap">${ic('swap')}</button></div>`:'')+xcard(k,lab[k]||human(k),p[k])});
  if(!keys.length)cards='<p class="mut pad">This expression has no parameters.</p>'}
 return head+`<div class="rbody"><div class="pad" style="text-align:center">${xbtn('xwrap','','Wrap in expression')}</div><div class="pad"><span class="mut">Set to: </span>${xbtn('xtype','',esc(xname(t)))}</div><div class="pad">${cards}</div><div class="pad">${xbtn('xrawo','','Edit as JSON')}</div></div>`}
function vXt(){const rec=(xrecent.length?[['recent',xrecent]]:[]).concat(XC);
 return hdr('CHOOSE EXPRESSION TYPE','xtback')+`<div class="rbody">${rec.map(([g,its])=>`<div class="pk"><div class="cat">${esc(human(g))}</div>${its.map(n=>`<button class="ci" data-a="xpick" data-n="${esc(n)}">${esc(xname(n)[0].toUpperCase()+xname(n).slice(1))}</button>`).join('')}</div>`).join('')}</div>`}
let xrecent=[];
function xact(a,d,b){
 if(a=='expr'){view={v:'ex',p:d.p,k:d.k,st:[]};return paint()}
 if(a=='xback'){if(view.st.length){view.st.pop();return paint()}view={v:'edit'};return sync()}
 if(a=='xbp'){const q=xget()?.params;if(q)pickProp(b,q,d.k,'set behavior property',sync);return}
 if(a=='xo'){const v=xget(),p=v?.params;if(!p)return;if(typeof p[d.xk]=='number'){/* constants edit inline; the flask turns them into an expression */}view.st.push(d.xk);return paint()}
 if(a=='xtype'){view={...view,v:'xt'};return paint()}
 if(a=='xtback'){view={...view,v:'ex'};return paint()}
 if(a=='xpick'){const old=xget(),nw=xmk(d.n);
  if(d.n=='number')xset(xval(old));
  else{if(old?.params&&d.n!='variable'&&d.n!='ticker')for(const k of Object.keys(nw.params))if(k in old.params)nw.params[k]=old.params[k];
   if(xisC(old)&&d.n!='random'&&d.n!='variable'&&d.n!='ticker'&&XS[d.n]?.length)nw.params[XS[d.n][0][0]]=xval(old);
   xset(nw)}
  xrecent=[d.n,...xrecent.filter(y=>y!=d.n)].slice(0,4);view={...view,v:'ex'};return sync()}
 if(a=='xwrap'){const old=xget();xset({expressionType:'+',params:{lhs:old??0,rhs:0}});return sync()}
 if(a=='xswap'){const v=xget(),p=v?.params;if(!p)return;const k=Object.keys(p).filter(x=>XS[v.expressionType]?XS[v.expressionType].some(s=>s[0]==x):true).slice(0,2);if(k.length<2)return;[p[k[0]],p[k[1]]]=[p[k[1]],p[k[0]]];return sync()}
 if(a=='xstep'){const v=xget();if(xisC(v)&&!view.st.length&&!d.xk)return;
  if(d.xk=='value'&&xtype(v)=='number'){xset(R(xval(v)+ +d.d,5));return sync()}
  const p=v?.params;if(!p)return;const c=p[d.xk];p[d.xk]=typeof c=='object'?{...c,params:{value:R(xval(c)+ +d.d,5)}}:R((+c||0)+ +d.d,5);return sync()}
 if(a=='xtog'){const p=xget()?.params;if(p){p[d.xk]=!p[d.xk];sync()}return}
 if(a=='xrawo'){view.raw=true;return paint()}
 if(a=='xrawx'){view.raw=false;return paint()}
 if(a=='xrawok'){let x;try{x=JSON.parse($('#xraw').value)}catch(e){return say('Invalid JSON: '+e.message)}xset(x);view.raw=false;return sync()}}
function xin(t){ // edits typed into the expression sheet
 if('xn'in t.dataset){const v=xget();if(t.value.trim()===''||isNaN(+t.value))return paint();
  if(t.dataset.xn=='value'&&xtype(v)=='number'){xset(+t.value);return sync()}
  const p=v?.params;if(!p)return;const c=p[t.dataset.xn];p[t.dataset.xn]=typeof c=='object'?{...c,params:{value:+t.value}}:+t.value;return sync()}
 if('xs'in t.dataset){const p=xget()?.params;if(p){p[t.dataset.xs]=t.value;sync()}return}
 if(t.id=='xvar'){const v=xget();if(v?.params)v.params.variableId=vref(t.value);return sync()}}

function paint(){const e=root(),dim=$('#redim'),pp=$('#repop'),was=!e.hidden;
 if(view&&view.v!='pick'&&!cur())view=null;
 e.hidden=dim.hidden=!view;
 if(view){const y=e.querySelector('.rbody')?.scrollTop||0,same=e.dataset.v==view.v,key=JSON.stringify([view.v,view.kind,view.p,view.k,view.st]),fade=crossfade(e,was&&e.dataset.k!=key);e.dataset.k=key;
  e.innerHTML=view.v=='edit'?vEdit():view.v=='pick'?vPick():view.v=='menu'?vMenu():view.v=='tags'?vTags():view.v=='ex'?vEx():view.v=='xt'?vXt():vText();if(!same)e.dataset.x=e.dataset.x=='a'?'b':'a';e.dataset.v=view.v;
  const b=e.querySelector('.rbody');if(b&&same)b.scrollTop=y;fade();
  if(view.v=='text')setTimeout(()=>{const t=$('#retx');if(t){t.focus();t.select&&t.select()}},60)}
 pp.hidden=!pop;
 if(pop){const r=pop.r,left=Math.max(8,Math.min(r.left,innerWidth-230)),top=r.bottom+4;
  pp.innerHTML=`<div class="pm" style="left:${left}px;top:${top}px;max-height:${Math.max(120,innerHeight-top-8)}px">${pop.items.map(([v,t])=>`<button data-a="popv" data-v="${esc(v)}"><span class="ck">${v==pop.cur?ic('check','s'):''}</span>${esc(t)}</button>`).join('')}</div>`}}
// ---- edits ----
function sync(){fin();commit();chrome();render();draw();paint()}
function fin(){if(pend&&pend.response){const a=rs();a.push({index:nextIdx(a),trigger:pend.trigger,response:pend.response});ri=a.length-1;pend=null}}
function shut(){view=null;pop=null;pend=null;ri=null;draw();paint()}
function pickView(kind,mode,path){view={v:'pick',kind,mode,path,q:'',col:new Set()};pop=null;paint()}
function op(p,v){let par,k,n;try{[par,k]=loc(p);n=par[k]}catch(e){return}if(!isN(n))return;const q=n.params||={};
 if(v=='down'){const m=q.nextResponse;if(!isN(m))return;const nx=(m.params||={}).nextResponse;if(nx)q.nextResponse=nx;else delete q.nextResponse;m.params.nextResponse=n;par[k]=m}
 else if(v=='copy'){const x=structuredClone(n);delete x.params.nextResponse;clip={node:x};say('Copied')}
 else if(v=='paste'&&clip?.node){const x=structuredClone(clip.node);if(q.nextResponse)x.params.nextResponse=q.nextResponse;q.nextResponse=x}
 else if(v.startsWith('wrap:'))par[k]=wrap(n,v.slice(5));
 else if(v=='swap')[q.then,q.else]=[q.else,q.then];
 else if(v=='rm')remove(par,k,n)}
function choose(name){const v=view,p=v.path;let par,k;
 if(v.kind=='trg'){if(v.mode=='new'){pend={trigger:newT(name)};ri=null}else{[par,k]=loc(p);par[k]=newT(name)}}
 else if(v.kind=='cnd'){[par,k]=loc(p);par[k]=newC(name)}
 else{[par,k]=loc(p);const n=par[k],q=n?.params;
  if(v.mode=='set')par[k]=newR(name);
  else if(v.mode=='else')q.else=newR(name);
  else if(v.mode=='after'){const x=newR(name);if(q.nextResponse)x.params.nextResponse=q.nextResponse;q.nextResponse=x}
  else if(v.mode=='before'){const x=newR(name);x.params.nextResponse=n;par[k]=x}
  else if(v.mode=='replace'){const x=newR(name);if(q.nextResponse)x.params.nextResponse=q.nextResponse;par[k]=x}}
 view={v:'edit'};sync()}
// ---- engine metadata: parameter names/types and behavior ids read from libcastle-core ----
const COL={r:0.14117,g:0.13333,b:0.20392,a:1},COLB={r:0.89019,g:0.90196,b:1,a:1};
// every parameter a node can take, with its default, so unset ones are still editable
const SPEC={create:{entryId:'',coordinateSystem:'relative position',xOffset:0,yOffset:0,angle:0,distance:0,xAbsolute:0,yAbsolute:0,depth:'in front of all actors',action:'none'},
 'create text':{content:'',foregroundColor:COL,backgroundColor:COLB,action:'dismiss'},
 'act on':{relation:'all',tag:''},'act on closest':{relation:'all',tag:''},
 'save variable to scoped leaderboard':{variableId:'',scope:'global',dailyScopeTimezone:'',customScope:0},
 'show scoped leaderboard':{variableId:'',type:'high',label:'',scope:'global',dailyScopeTimezone:'',customScope:0},
 'show leaderboard':{variableId:'',type:'high',label:''},'send player to card':{card:{}},
 'set layer visible':{layer:1,visible:true},'is layer visible':{layer:1},'is in screen':{screenType:'feed'},
 'play song':{loop:false,quantize:false},'stop track':{trackIndex:0},'mute track':{trackIndex:0},'unmute track':{trackIndex:0},'set clock tempo':{tempo:120},exists:{actor:{kind:'self',tag:''}}};
const WHEN={create:{xOffset:q=>q.coordinateSystem=='relative position',yOffset:q=>q.coordinateSystem=='relative position',angle:q=>q.coordinateSystem=='relative angle and distance',distance:q=>q.coordinateSystem=='relative angle and distance',xAbsolute:q=>q.coordinateSystem=='absolute position',yAbsolute:q=>q.coordinateSystem=='absolute position'}};
for(const k of['save variable to scoped leaderboard','show scoped leaderboard'])WHEN[k]={dailyScopeTimezone:q=>q.scope=='daily',customScope:q=>q.scope=='scoped'};
// SPEC/WHEN describe responses and conditions; a trigger can share a name with one ('create') and must not inherit them
const isTrg=n=>[pend,...rs()].some(r=>r&&r.trigger===n),spec=n=>isTrg(n)?{}:SPEC[n.name]||{};
const pval=(n,k)=>n.params?.[k]??spec(n)[k];
function pkeys(n){const q=n.params||{},sp=spec(n),w=WHEN[n.name]||{},eff={...sp,...q};
 return[...new Set([...Object.keys(sp),...Object.keys(q)])].filter(k=>k!='nextResponse'&&!isN(q[k])&&!HID.has(k)&&k!='colorsAreCustomized'&&(!w[k]||w[k](eff)))}
const isCol=v=>v&&typeof v=='object'&&['r','g','b'].every(k=>typeof v[k]=='number');
const colHex=c=>'#'+[c.r,c.g,c.b].map(v=>Math.round(v*255).toString(16).padStart(2,'0')).join('');
// parameters the engine reads as expressions: these open the expression editor, never raw JSON
const EXPR=new Set(['xOffset','yOffset','angle','distance','xAbsolute','yAbsolute','probability','lerp','speed','seed','setToValue','byValue','changeBy','duration','count','value','frame','layer','tempo','customScope','lhs','rhs']);
const PICKS={coordinateSystem:['relative position','relative angle and distance','absolute position'],depth:['in front of all actors','in front of this actor','behind this actor','behind all actors'],relation:['all','creator','created'],screenType:[['feed','in a feed'],['editor','in the editor']],trackIndex:[[0,'track 1'],[1,'track 2'],[2,'track 3'],[3,'track 4']]};
function picks(n,k){
 if(k=='action'&&n.name=='create')return[['none','nothing'],['perform response','perform a response on the new actor']];
 if(k=='action'&&n.name=='create text')return[['dismiss','dismisses when tapped'],['none','does nothing when tapped'],['perform response','performs a response when tapped']];
 if(k=='scope'&&/leaderboard/.test(n.name))return[['global','global'],['daily','daily'],['scoped','a custom scope']];
 if(k=='type'&&/leaderboard/.test(n.name))return[['high','high scores'],['low','low scores']];
 return PICKS[k]?.map(x=>Array.isArray(x)?x:[x,x])}
// behaviors and the properties that "modify" can reach
const PROPS={1:['x','y','angle','widthScale','heightScale','visible','relativeToCamera'],7:['vx','vy','angularVelocity','density'],13:['vx','vy','rotationsPerSecond'],6:['bounciness'],8:['gravity'],9:['isRotationAllowed'],10:['motionSlowdown','rotationSlowdown'],11:['friction'],12:['maximumSpeed'],14:['speed'],15:[],21:['speed','turnFriction'],18:['value','minValue','maxValue'],19:['content','visible','order','fontSize','fontSizeScale','opacity'],20:['currentFrame','initialFrame','framesPerSecond','loopStartFrame','loopEndFrame','opacity'],24:['zoom','angle'],25:['acceleration'],30:['backgroundColorEnabled','borderEnabled','shadowEnabled','borderRadius','borderWidth','dropShadowOffsetX','dropShadowOffsetY','dropShadowOpacity','dropShadowRotatesWithActor']};
// ids the engine can switch on and off
const TOGGLE=[1,5,6,7,8,9,10,11,12,13,14,15,17,18,19,20,21,22,24,25,30];
function behItems(n){return(n=='enable behavior'||n=='disable behavior'?TOGGLE:Object.keys(PROPS).map(Number).filter(i=>PROPS[i].length)).map(i=>[i,RULES.beh(i)]).sort((a,b)=>a[1].localeCompare(b[1]))}
function popup(el,items,cur,fn){pop={items,cur,fn,r:el.getBoundingClientRect()};paint()}
function pickProp(el,q,k,name,done){
 if(k=='behaviorId')return popup(el,behItems(name),q.behaviorId,v=>{q.behaviorId=+v;if(q.propertyName!=null&&!PROPS[+v]?.includes(q.propertyName))q.propertyName=PROPS[+v]?.[0]||'';done()});
 popup(el,(PROPS[q.behaviorId]||[]).map(p=>[p,RULES.pl(p)]),q.propertyName,v=>{q.propertyName=v;done()})}
function pc(el){const p=el.dataset.p,k=el.dataset.k,n=at(p);if(!isN(n))return;const q=n.params||={},v=pval(n,k)??false;
 if(k=='behaviorId'||k=='propertyName')return pickProp(el,q,k,n.name,sync);
 const opts=picks(n,k);if(opts)return popup(el,opts,v,x=>{q[k]=typeof v=='number'?+x:x;sync()});
 if(k=='card')return popup(el,[...document.querySelectorAll('#card option')].map(o=>[o.value,o.textContent]),v.cardId,x=>{q.card={...q.card,cardId:x};sync()});
 if(k=='actor')return popup(el,['self','closest','other','creator','teller'].map(x=>[x,x]),v.kind,x=>{let tag=v.tag||'';if(x=='closest')tag=prompt('With which tag? (empty = any)',tag)??tag;q.actor={kind:x,tag};sync()});
 if(EXPR.has(k)&&(typeof v=='number'||v?.expressionType)){q[k]=v;view={v:'ex',p,k,st:[]};pop=null;return paint()}
 if(typeof v=='boolean'){q[k]=!v;return sync()}
 let o=null;
 if(k=='variableId'&&(typeof v=='string'||typeof v?.id=='string'))o={items:vars(),cur:typeof v=='object'?v.id:v,ty:typeof v=='object'?'vref':'str'};
 else if(k=='entryId')o={items:bps().map(([i,e])=>[i,e.title||i]),cur:v,ty:'str'};
 else if(k=='comparison')o={items:CMPN.map(c=>[c,CMPT[c]]),cur:v,ty:'str'};
 else if(k=='intervalType')o={items:[['second','seconds'],['beat','beat'],['bar','bar']],cur:v,ty:'str'};
 else if(k=='control'&&n.name=='set shared ownership')o={items:[['session','session controlled'],['player','player controlled']],cur:v,ty:'str'};
 if(o){if(!o.items.length)return say('Nothing to choose from yet');pop={...o,p,k,r:el.getBoundingClientRect()};return paint()}
 view={v:'text',p,k,ty:typeof v=='number'?'num':typeof v=='string'?'str':'json'};paint()}
function done(){const v=view,n=at(v.p);if(!isN(n))return;let x=$('#retx').value;
 if(v.ty=='num'){const s=x.trim();if(/^[{\[]/.test(s)){try{x=JSON.parse(s)}catch(e){return say('Invalid JSON: '+e.message)}}else{if(s===''||isNaN(+s))return say('Not a number');x=+s}}
 else if(v.ty=='json'){try{x=JSON.parse(x)}catch(e){return say('Invalid JSON: '+e.message)}}
 (n.params||={})[v.k]=x;view={v:'edit'};sync()}
function act(b){const d=b.dataset,a=d.a;
 if(/^x[a-z]+$/.test(a)||a=='expr')return xact(a,d,b);
 if(a=='close')return shut();
 if(a=='back'){if(view.v=='pick'&&view.mode=='new')return shut();view={v:'edit'};pop=null;return paint()}
 if(a=='pt')return pickView('trg','set',d.p);
 if(a=='pn')return pickView('cnd','set',d.p);
 if(a=='menu'){view={v:'menu',p:d.p};return paint()}
 if(a=='expr'){view={v:'text',p:d.p,k:d.k,ty:'json'};return paint()}
 if(a=='step'){const n=at(d.p);if(!isN(n))return;(n.params||={})[d.k]=R((+n.params[d.k]||0)+ +d.d,5);return sync()}
 if(a=='padd')return pickView('rsp',d.m,d.p);
 if(a=='pc'&&d.k=='tag'){view={v:'tags',p:d.p,k:d.k};return paint()}
 if(a=='pc')return pc(b);
 if(a=='tgt'||a=='tgnew'){const n=at(view.p);if(!isN(n))return;const q=n.params||={},multi=n.name=='add tag'||n.name=='remove tag',t=a=='tgt'?d.t:tagList($('#rtagnew').value)[0];if(!t)return;
  q[view.k]=a=='tgt'?tagToggle(q[view.k],t,multi):multi?tagList((q[view.k]||'')+' '+t).join(' '):t;return sync()}
 if(a=='sndsrc'){const n=at(d.p);if(!isN(n))return;pop={items:[['sfxr','generated effect'],['library','from my files']],cur:n.params?.type,ty:'str',p:d.p,k:'type',r:b.getBoundingClientRect()};return paint()}
 if(a=='sndpick'){sndNode=at(d.p);const f=b.closest('.snd').querySelector('.sndfile');if(f){f.value='';f.click()}return}
 if(a=='sndplay'){const x=b.closest('.snd').querySelector('audio');if(!x)return;x.preservesPitch=false;x.playbackRate=Math.max(.25,Math.min(4,+x.dataset.rate||1));x.volume=Math.max(0,Math.min(1,+x.dataset.vol));x.currentTime=0;x.play().catch(e=>say(e.message));return}
 if(a=='sndcat'||a=='sndroll'){const n=at(d.p);if(!isN(n))return;const q=n.params||={};if(a=='sndcat')q.category=d.t;else q[d.k]=Math.floor(Math.random()*10000);return sync()}
 if(a=='cat'){view.col.has(d.g)?view.col.delete(d.g):view.col.add(d.g);return paint()}
 if(a=='pick')return choose(d.n);
 if(a=='done')return done();
 if(a=='mop'){const o=d.o,p=view.p;
  if(o=='before')return pickView('rsp','before',p);
  if(o=='replace'){const q=at(p)?.params||{};if((isN(q.then)||isN(q.else)||isN(q.body))&&!confirm('Replacing this drops what is inside it. Continue?'))return;return pickView('rsp','replace',p)}
  op(p,o);view={v:'edit'};return sync()}
 if(a=='rcopy'){clip={rule:structuredClone(rs()[ri])};return say('Rule copied. Use "Paste copied rule" in the list.')}
 if(a=='rdel'){if(!confirm('Delete this rule?'))return;rs().splice(ri,1);view=null;ri=null;return sync()}
 if(a=='rup'||a=='rdn'){const j=a=='rup'?ri-1:ri+1,r=rs();if(!r[j])return;[r[ri],r[j]]=[r[j],r[ri]];[r[ri].index,r[j].index]=[r[j].index,r[ri].index];ri=j;return sync()}}  // order and index stay in step
function root(){let e=$('#re');if(e)return e;
 document.body.insertAdjacentHTML('beforeend','<div id="redim" hidden></div><div id="re" hidden></div><div id="repop" hidden></div>');e=$('#re');
 e.onclick=ev=>{const b=ev.target.closest('button');if(b&&b.dataset.a)act(b)};
 $('#repop').onclick=ev=>{const b=ev.target.closest('button[data-a="popv"]');if(!b){pop=null;return paint()}
  if(pop.fn){const f=pop.fn;pop=null;f(b.dataset.v);return paint()}
  const{p,k,ty}=pop,n=at(p);pop=null;if(isN(n)){const q=n.params||={};q[k]=ty=='vref'?{...q[k],id:b.dataset.v,scope:vscope(b.dataset.v)}:b.dataset.v}sync()};
 $('#redim').onclick=()=>act({dataset:{a:view?.v=='edit'?'close':'back'}});
 e.onchange=ev=>{const t=ev.target;
 if('col'in t.dataset){const m=at(t.dataset.p),k=t.dataset.k;if(!isN(m))return;const h=t.value,q=m.params||={};q[k]={r:parseInt(h.slice(1,3),16)/255,g:parseInt(h.slice(3,5),16)/255,b:parseInt(h.slice(5,7),16)/255,a:pval(m,k)?.a??1};if(m.name=='create text')q.colorsAreCustomized=true;return sync()}
 if(view?.v=='ex')return xin(t);if(t.classList.contains('sndfile'))return sndUpload(t.files[0]);
 if('sid'in t.dataset){const m=at(t.dataset.p),v=t.value.trim();if(!isN(m))return;if(v&&!/^[\w-]+$/.test(v))return say('That is not a sound id');(m.params||={}).uploadUrl=v?`https://audio.castle.xyz/${v}.mp3`:'';m.params.recordingUrl='';return sync()}
 if('num'in t.dataset){const m=at(t.dataset.p);if(t.value.trim()===''||isNaN(+t.value))return paint();if(isN(m)){(m.params||={})[t.dataset.k]=+t.value;sync()}return}const n=view&&view.v=='snd'?at(view.p):null;if(!isN(n))return;
  if(t.dataset.snd){const v=+t.value;if(t.value.trim()===''||isNaN(v))return paint();n.params[t.dataset.snd]=v;sync()}else if(t.dataset.sndb){n.params[t.dataset.sndb]=t.checked;sync()}};
 e.oninput=ev=>{if(ev.target.id=='req'){view.q=ev.target.value;const l=$('#relist');if(l)l.innerHTML=list()}};
 e.onkeydown=ev=>{if(ev.key=='Enter'&&ev.target.id=='retx'&&ev.target.tagName=='INPUT'){ev.preventDefault();done()}};
 return e}
// ---- the list on the Logic tab ----
function html(c){C=c;const a=c.Rules?.rules||[];
 let h=a.map((r,i)=>`<button class="rcard" data-re="open" data-i="${i}">${RULES.html(r)}</button>`).join('');
 if(!a.length)h='<div class="mut">No rules yet.</div>';
 return h+(clip?.rule?'<div class="row"><button class="chip soft" data-re="pasterule">Paste copied rule</button></div>':'')}
function click(t,c){C=c;const d=t.dataset;
 if(d.re=='open'){ri=+d.i;pend=null;view={v:'edit'};paint();return false}
 if(d.re=='new'){ri=null;pend=null;pickView('trg','new','');return false}
 if(d.re=='pasterule'&&clip?.rule){const a=rs(),n=structuredClone(clip.rule);n.index=nextIdx(a);a.push(n);ri=a.length-1;view={v:'edit'};paint();return true}
 return false}
const change=()=>false;
return{html,click,change}})();
