#pragma once
// Веб-интерфейс (single-file, vanilla JS/CSS). Источник правды для UI.
static const char TURRET_UI_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, user-scalable=no">
<title>ESP32 Turret</title>
<style>
:root{--bg:#1e1f22;--card:#2a2c31;--acc:#3ecf8e;--txt:#e8e8e8}
*{box-sizing:border-box;margin:0;padding:0}
body{background:var(--bg);color:var(--txt);font-family:system-ui,-apple-system,sans-serif;min-height:100vh;display:flex;flex-direction:column}
header{display:flex;align-items:center;gap:10px;padding:10px 14px;background:var(--card);flex-wrap:wrap}
.dot{width:10px;height:10px;border-radius:50%;background:#f66;flex:0 0 auto}
.dot.ok{background:var(--acc)}
main{display:flex;flex:1;gap:12px;padding:12px;flex-wrap:wrap;align-items:flex-start}
.video{flex:1 1 420px;display:flex;align-items:center;justify-content:center;background:#000;border-radius:10px;min-height:280px;overflow:hidden}
.video img{max-width:100%;max-height:75vh;display:block}
.panel{flex:1 1 300px;display:flex;flex-direction:column;gap:12px;min-width:280px}
.card{background:var(--card);border-radius:10px;padding:12px}
.card h3{font-size:12px;opacity:.65;margin-bottom:8px;text-transform:uppercase;letter-spacing:.6px}
.row{display:flex;align-items:center;gap:10px;margin:6px 0}
.row label{flex:0 0 72px;font-size:14px}
input[type=range]{flex:1;accent-color:var(--acc);min-width:80px}
.val{flex:0 0 48px;text-align:right;font-variant-numeric:tabular-nums;font-size:14px}
select{background:#34373e;color:var(--txt);border:none;border-radius:8px;padding:8px;flex:1}
button{background:#34373e;color:var(--txt);border:none;border-radius:8px;padding:8px 10px;font-size:15px;cursor:pointer;min-height:42px;user-select:none;-webkit-user-select:none;touch-action:manipulation}
button:active{background:var(--acc);color:#111}
.buttons{display:grid;grid-template-columns:repeat(5,1fr);gap:8px}
.d-pad{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin-top:10px}
.arrow{min-height:56px;font-size:22px;touch-action:none}
.center{background:#232529}
#lightBtn{flex:1}
footer{padding:8px 14px;font-size:12px;opacity:.55;text-align:center}
</style>
</head>
<body>
<header>
  <span class="dot" id="dot"></span>
  <strong>ESP32 Turret</strong>
  <span id="info" style="opacity:.7;font-size:13px"></span>
  <span style="flex:1"></span>
  <button id="reboot" style="padding:6px 12px;font-size:13px">Перезагрузка</button>
</header>
<main>
  <div class="video"><img id="img" alt="видео"></div>
  <div class="panel">

    <div class="card">
      <h3>Управление (зажать стрелку — вращение)</h3>
      <div class="row"><label>Pan</label><input type="range" id="pan" min="0" max="180" value="90"><span class="val" id="panv">90°</span></div>
      <div class="row"><label>Tilt</label><input type="range" id="tilt" min="0" max="180" value="60"><span class="val" id="tiltv">60°</span></div>
      <div class="d-pad">
        <span></span><button class="arrow" data-dx="0" data-dy="-1">▲</button><span></span>
        <button class="arrow" data-dx="-1" data-dy="0">◀</button>
        <button class="center" id="center" title="В центр">●</button>
        <button class="arrow" data-dx="1" data-dy="0">▶</button>
        <span></span><button class="arrow" data-dx="0" data-dy="1">▼</button><span></span>
      </div>
      <div class="row" style="margin-top:8px"><label>Скорость</label><input type="range" id="speed" min="1" max="10" value="2"><span class="val" id="speedv">2</span></div>
    </div>

    <div class="card">
      <h3>Пресеты</h3>
      <div class="buttons">
        <button data-preset="center">Центр</button>
        <button data-preset="top">Вверх</button>
        <button data-preset="bottom">Вниз</button>
        <button data-preset="left">Левый</button>
        <button data-preset="right">Правый</button>
      </div>
    </div>

    <div class="card">
      <h3>Подсветка (onboard LED)</h3>
      <div class="row"><button id="lightBtn">🔆 Включить</button></div>
      <div class="row"><label>Яркость</label><input type="range" id="light" min="0" max="255" value="200"><span class="val" id="lightv">200</span></div>
    </div>

    <div class="card">
      <h3>Видео</h3>
      <div class="row"><label>Качество</label><input type="range" id="quality" min="4" max="63" value="12"><span class="val" id="qv">12</span></div>
      <div class="row"><label>FPS</label><input type="range" id="fps" min="5" max="30" value="25"><span class="val" id="fpsv">25</span></div>
      <div class="row"><label>Разреш.</label><select id="size"><option value="0">640 × 480</option><option value="1" disabled>800 × 480 (PSRAM)</option></select></div>
      <div class="row">
        <button id="fx" style="flex:1">Отразить</button>
        <button id="rot" style="flex:1">Повернуть 90°</button>
      </div>
    </div>

  </div>
</main>
<footer id="foot">ESP32 Web Turret</footer>

<script>
(function(){
"use strict";
var host=location.hostname;
var img=document.getElementById('img'),dot=document.getElementById('dot');
var curUrl=null,ws=null;

function api(p){return fetch('http://'+host+'/api/'+p);}
function apiGet(p){return fetch('http://'+host+'/api/'+p).then(function(r){return r.json();})['catch'](function(){return null;});}

/* ---- видео: WebSocket ---- */
function connect(){
  try{ ws=new WebSocket('ws://'+host+'/ws/camera'); }
  catch(e){ setTimeout(connect,2000); return; }
  ws.binaryType='blob';
  ws.onopen=function(){dot.className='dot ok';};
  ws.onclose=function(){dot.className='dot';setTimeout(connect,2000);};
  ws.onmessage=function(e){
    if(curUrl){URL.revokeObjectURL(curUrl);}
    curUrl=URL.createObjectURL(e.data);
    img.src=curUrl;
  };
}
connect();

/* ---- стрелки: зажать -> вращение ---- */
var tmr=null;
function stopMove(){if(tmr){clearInterval(tmr);tmr=null;}}
function startMove(dx,dy){
  stopMove();
  api('move?dx='+dx+'&dy='+dy);
  tmr=setInterval(function(){api('move?dx='+dx+'&dy='+dy);},120);
}
var arrows=document.querySelectorAll('.arrow');
for(var i=0;i<arrows.length;i++){
  (function(b){
    var dx=parseInt(b.getAttribute('data-dx'),10);
    var dy=parseInt(b.getAttribute('data-dy'),10);
    b.addEventListener('pointerdown',function(e){e.preventDefault();startMove(dx,dy);});
    b.addEventListener('pointerup',stopMove);
    b.addEventListener('pointerleave',stopMove);
    b.addEventListener('pointercancel',stopMove);
    b.addEventListener('contextmenu',function(e){e.preventDefault();});
  })(arrows[i]);
}
window.addEventListener('pointerup',stopMove);
window.addEventListener('blur',stopMove);

/* ---- пресеты ---- */
var pb=document.querySelectorAll('[data-preset]');
for(var j=0;j<pb.length;j++){
  (function(b){
    b.addEventListener('click',function(){api('preset?name='+b.getAttribute('data-preset'));});
  })(pb[j]);
}
document.getElementById('center').addEventListener('click',function(){api('preset?name=center');});

/* ---- слайдеры ---- */
function bindSlider(id,param,apiName,valId,suffix){
  var el=document.getElementById(id),v=document.getElementById(valId);
  el.addEventListener('change',function(){
    v.textContent=el.value+(suffix||'');
    api(apiName+'?'+param+'='+el.value);
  });
}
var panEl=document.getElementById('pan'),panv=document.getElementById('panv');
var tiltEl=document.getElementById('tilt'),tiltv=document.getElementById('tiltv');
bindSlider('pan','deg','pan','panv','\u00B0');
bindSlider('tilt','deg','tilt','tiltv','\u00B0');
bindSlider('speed','deg','speed','speedv','');
bindSlider('quality','val','quality','qv','');
bindSlider('fps','val','fps','fpsv','');

/* ---- подсветка ---- */
var lightOn=false;
var lightBtn=document.getElementById('lightBtn');
var lightEl=document.getElementById('light'),lightv=document.getElementById('lightv');
function setLightUi(on,val){
  lightOn=on;
  lightBtn.textContent=on?'\uD83D\uDD06 Выключить':'\uD83D\uDD06 Включить';
  if(val!==undefined&&val!==null){lightEl.value=val;lightv.textContent=val;}
}
lightBtn.addEventListener('click',function(){
  setLightUi(!lightOn);
  api('light?on='+(lightOn?1:0));
});
lightEl.addEventListener('change',function(){
  var v=parseInt(lightEl.value,10);
  lightv.textContent=v;
  setLightUi(v>0,v);
  api('light?val='+v);
});

/* ---- видео-настройки ---- */
document.getElementById('size').addEventListener('change',function(){
  api('size?svga='+this.value);
});
var fxOn=false,rotA=0;
function applyFx(){
  img.style.transform=(fxOn?'scaleX(-1) ':'')+(rotA?('rotate('+rotA+'deg)'):'');
}
document.getElementById('fx').addEventListener('click',function(){fxOn=!fxOn;applyFx();});
document.getElementById('rot').addEventListener('click',function(){rotA=(rotA+90)%360;applyFx();});
document.getElementById('reboot').addEventListener('click',function(){
  if(confirm('Перезагрузить камеру?')){api('reboot');}
});

/* ---- состояние ---- */
setInterval(function(){
  apiGet('state').then(function(s){
    if(!s||!s.ok)return;
    if(document.activeElement!==panEl){panEl.value=s.pan_goal;panv.textContent=s.pan_goal+'\u00B0';}
    if(document.activeElement!==tiltEl){tiltEl.value=s.tilt_goal;tiltv.textContent=s.tilt_goal+'\u00B0';}
    if(s.light_on!==lightOn){setLightUi(s.light_on,s.light_val);}
  });
},2000);

apiGet('config').then(function(c){
  if(!c||!c.ok)return;
  document.getElementById('info').textContent=
    c.mdns+' \u2022 IP '+c.ip+' \u2022 FW '+c.fw+(c.psram?' \u2022 PSRAM':'')+(c.ap?' \u2022 AP':'');
  if(!c.psram){
    var sz=document.getElementById('size');
    if(sz.options[1]){sz.options[1].disabled=true;sz.options[1].textContent='800 \u00D7 480 (нужен PSRAM)';}
  }
  document.getElementById('foot').textContent='ESP32 Web Turret '+c.fw;
});
})();
</script>
</body>
</html>
)HTML";
