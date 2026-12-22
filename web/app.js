'use strict';
const $=id=>document.getElementById(id);
const canvas=$('screen'),ctx=canvas.getContext('2d',{alpha:false});
let access=sessionStorage.getItem('access')||'';
if(/^#[0-9a-f]{64}$/.test(location.hash)){
  access=location.hash.slice(1);
  sessionStorage.setItem('access',access);
  history.replaceState(null,'','/');
}
let state='', frame='',pointer=null,lastMove=0;
const captions={
  locked:['Закрыто','Введи ключ доступа'],boot:['Запуск','Ожидание запуска…'],live:['В сети',''],off:['Остановлен','Android остановлен'],
  missing:['Нет профиля','Сначала установи Android в androliz'],
  stopping:['Остановка','Сохранение состояния…'],lost:['Нет связи','Сервер недоступен']
};
function show(next){
  if(next===state)return;
  state=next;
  document.body.dataset.state=next;
  const [label,info]=captions[next];
  $('status').textContent=label;
  $('message').textContent=info;
  $('unlock').hidden=next!=='locked';
  $('restart').hidden=!['off','lost','missing'].includes(next);
  $('restart').textContent=next==='off'?'Запустить':'Повторить';
  document.querySelector('.loader').hidden=!['boot','stopping'].includes(next);
  document.querySelectorAll('nav button:not(#full)').forEach(b=>b.disabled=next!=='live');
  $('power').disabled=next!=='live';
  if(next!=='live'){frame='';$('size').textContent=location.protocol==='https:'?'Облачный профиль':'Локальный профиль';}
}
function api(msg){
  return fetch('/api',{method:'POST',headers:{'Content-Type':'application/json','X-Androliz':'1','X-Androliz-Key':access},body:JSON.stringify(msg),signal:AbortSignal.timeout(6000)});
}
let queue=Promise.resolve();
function command(msg){
  queue=queue.then(()=>api(msg)).then(res=>{if(!res.ok)throw Error();return res.json()}).catch(()=>show('lost'));
}
let timer,running=false,quiet=0;
async function poll(){
  if(running)return;
  running=true;
  let delay=750;
  try {
    if(state==='locked'){delay=10000;return}
    const r=await api({op:'frame',frame});
    if(r.status===401){show('locked');delay=10000;return}
    if(!r.ok)throw Error();
    if(r.headers.get('Content-Type')==='image/jpeg'){
      const image=await createImageBitmap(await r.blob());
      const w=image.width,h=image.height;
      if(canvas.width!==w||canvas.height!==h){canvas.width=w;canvas.height=h}
      document.body.classList.toggle('landscape',w>h);
      document.querySelector('.device').style.setProperty('--ratio',w/h);
      ctx.drawImage(image,0,0);image.close();
      frame=r.headers.get('X-Frame');
      $('size').textContent=w+' × '+h;
      quiet=0;show('live');
    }else{
      const data=await r.json();show(data.state);quiet++;
    }
    if(state==='live')delay=pointer!==null||quiet<8?55:180;
  }catch{show('lost');delay=1800}
  finally{running=false;timer=setTimeout(poll,document.hidden?20000:delay)}
}
function wake(){clearTimeout(timer);quiet=0;poll()}
document.addEventListener('visibilitychange',wake);
function sendTouch(e,press){
  const r=canvas.getBoundingClientRect();
  command({op:'touch',press,x:(e.clientX-r.left)/r.width,y:(e.clientY-r.top)/r.height});
}
canvas.onpointerdown=e=>{
  if(state!=='live'||e.button!==0||pointer!==null)return;
  canvas.focus();pointer=e.pointerId;canvas.setPointerCapture(pointer);
  sendTouch(e,true);
};
canvas.onpointermove=e=>{
  if(e.pointerId===pointer && performance.now()-lastMove>=30){lastMove=performance.now();sendTouch(e,true)}
};
canvas.onpointerup=canvas.onpointercancel=canvas.onlostpointercapture=e=>{
  if(e.pointerId===pointer){pointer=null;sendTouch(e,false)}
};
const key=key=>command({op:'key',key});
canvas.oncontextmenu=e=>{e.preventDefault();key('GoBack')};
document.querySelectorAll('[data-key]').forEach(b=>b.onclick=()=>{key(b.dataset.key);canvas.focus()});
document.querySelectorAll('[data-op]').forEach(b=>b.onclick=()=>{command({op:b.dataset.op});canvas.focus()});
document.addEventListener('keydown',e=>{
  if(state!=='live'||document.querySelector('dialog[open]')||e.ctrlKey||e.metaKey||e.target.tagName==='BUTTON'&&['Enter',' '].includes(e.key))return;
  const k=e.altKey?({KeyH:'GoHome',KeyR:'AppSwitch'})[e.code]:e.key==='Escape'?'GoBack':e.key;
  if(k&&(k.length===1||['Enter','GoBack','GoHome','AppSwitch','Backspace','Delete','ArrowLeft','ArrowUp','ArrowDown','ArrowRight'].includes(k))){
    e.preventDefault();key(k)
  }
});
$('shot').onclick=()=>{
  const a=document.createElement('a');a.download='androliz-'+Date.now()+'.png';a.href=canvas.toDataURL();a.click()
};
$('help').onclick=()=>$('tips').showModal();
$('power').onclick=()=>{$('confirm').returnValue='';$('confirm').showModal()};
$('confirm').onclose=()=>{if($('confirm').returnValue==='stop'){show('stopping');command({op:'stop'})}};
$('restart').onclick=()=>{show('boot');command({op:'start'});queue.then(wake)};
$('full').onclick=()=>document.fullscreenElement?document.exitFullscreen():document.body.requestFullscreen();
$('full').hidden=!document.fullscreenEnabled;
$('unlock').onsubmit=e=>{
  e.preventDefault();
  access=$('secret').value.trim();$('secret').value='';
  sessionStorage.setItem('access',access);show('boot');wake()
};
show('boot');poll();
