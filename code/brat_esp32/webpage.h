// webpage.h : interface de pilotage du robot BRAT (servie par l'ESP32 sur 192.168.4.1)
// Accueil avec 4 modes (Test, Attaque, Canard, Capteur), mode clair/sombre, FR/EN,
// volume, barre d'etat, arret d'urgence a appui maintenu.
#pragma once

const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="fr">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1">
<title>BRAT</title>
<style>
:root{--bg:#0b0b0d;--card:#141417;--line:#26262b;--txt:#f2f2f4;--sub:#8a8a93;
--blue:#5b8cff;--green:#3ecf6e;--orange:#ff8a3d;--yellow:#f5c542;--red:#ff4d4d;--cyan:#33c7e0;--violet:#8f8cff}
body.light{--bg:#f4f4f6;--card:#ffffff;--line:#dedee3;--txt:#141417;--sub:#6b6b74}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;height:100%}
body{background:var(--bg);color:var(--txt);font-family:-apple-system,Segoe UI,Roboto,Arial,sans-serif;
display:flex;flex-direction:column;max-width:520px;margin:0 auto;user-select:none}
header{display:flex;align-items:center;justify-content:space-between;padding:16px;border-bottom:1px solid var(--line)}
.brand b{font-size:20px;display:block}.brand small{color:var(--sub);font-size:12px}
.back{color:var(--blue);font-weight:600;cursor:pointer;font-size:15px}
.pills{display:flex;gap:6px}
.pill{border:1px solid var(--line);background:var(--card);color:var(--sub);border-radius:6px;padding:6px 9px;
font-size:11px;font-weight:700;letter-spacing:.5px;cursor:default}
.pill.btn{cursor:pointer}.pill.on{color:var(--green);border-color:var(--green)}
.pill.walk{color:var(--blue)}.pill.stop{color:var(--orange)}.pill.estop{color:var(--red);border-color:var(--red)}
main{flex:1;padding:16px;overflow:auto}
.kicker{color:var(--sub);font-size:11px;font-weight:700;letter-spacing:1px;text-transform:uppercase;margin:8px 0}
h1{font-size:30px;margin:6px 0 4px;line-height:1.1}h1 span{color:var(--violet)}
.lead{color:var(--sub);font-size:14px;margin:0 0 20px}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.card{position:relative;background:var(--card);border:1px solid var(--line);border-left:3px solid var(--c,var(--line));
border-radius:10px;padding:14px;cursor:pointer;transition:opacity .2s,transform .1s}
.card:active{transform:scale(.98)}
.card b{display:block;color:var(--c,var(--txt));font-size:15px;margin-bottom:4px}
.card small{color:var(--sub);font-size:12px}
.card .num{position:absolute;top:10px;right:12px;color:var(--line);font-size:12px}
.card .tag{display:inline-block;margin-top:10px;font-size:10px;font-weight:700;padding:3px 7px;border-radius:4px;
border:1px solid var(--c);color:var(--c)}
.card.wide{grid-column:1/3}.card.big{padding:30px 18px}.card.big b{font-size:20px}
.card.dis{opacity:.35;pointer-events:none}
.card.flat{--c:var(--line);display:flex;justify-content:space-between;align-items:center}
.card.flat b{color:var(--sub);margin:0}
.view{display:none}.view.act{display:block}
.dist{background:var(--card);border:1px solid var(--line);border-radius:12px;text-align:center;padding:26px 10px;margin-bottom:18px}
.dist .v{font-size:54px;font-weight:800}.dist .u{color:var(--sub);font-size:12px;letter-spacing:2px}
.dist .badge{display:inline-block;margin-top:10px;font-size:10px;font-weight:700;padding:4px 8px;border-radius:4px;border:1px solid var(--line);color:var(--sub)}
.dist .badge.ok{color:var(--green);border-color:var(--green)}.dist .badge.ko{color:var(--red);border-color:var(--red)}
.row{display:flex;justify-content:space-between;align-items:baseline;margin:4px 2px}
.row .val{color:var(--cyan);font-size:24px;font-weight:800}
input[type=range]{width:100%;margin:10px 0 18px;accent-color:var(--txt)}
.cycles{display:flex;align-items:center;gap:8px;margin-top:8px}
.cycles span{min-width:22px;text-align:center;font-weight:700}
.mini{border:1px solid var(--line);background:transparent;color:var(--txt);border-radius:6px;width:28px;height:26px;font-size:16px;cursor:pointer}
.estopbar{padding:12px 16px;border-top:1px solid var(--line)}
.estop{position:relative;overflow:hidden;width:100%;border:1px solid #5a1a1a;background:#1a0808;color:var(--red);
border-radius:10px;padding:14px;text-align:center;cursor:pointer}
body.light .estop{background:#ffeaea}
.estop b{display:block;font-size:13px;letter-spacing:1px}.estop small{font-size:11px;opacity:.8}
.estop .fill{position:absolute;left:0;top:0;bottom:0;width:0;background:rgba(255,77,77,.25)}
.estop.reset{border-color:var(--green);color:var(--green);background:transparent}
.vol{display:flex;align-items:center;gap:12px;padding:10px 16px;border-top:1px solid var(--line)}
.vol input{margin:0}.vol span{color:var(--sub);font-size:13px;min-width:22px;text-align:right}
footer{display:flex;justify-content:space-between;color:var(--sub);font-size:11px;padding:8px 16px 14px}
</style>
</head>
<body>
<header>
  <div id="hdHome" class="brand"><b>BRAT</b><small>Robot Remote</small></div>
  <div id="hdBack" class="back" style="display:none" onclick="go('home')">&lsaquo; <span data-t="modes"></span></div>
  <div class="pills">
    <div id="btTheme" class="pill btn" onclick="toggleTheme()">&#9728;</div>
    <div id="btLang" class="pill btn" onclick="toggleLang()">EN</div>
    <div id="pState" class="pill" style="display:none">IDLE</div>
    <div id="pNet" class="pill">OFFLINE</div>
  </div>
</header>

<main>
  <!-- ===== ACCUEIL ===== -->
  <section id="v-home" class="view act">
    <div class="kicker" data-t="kick"></div>
    <h1><span data-t="h1a" style="color:var(--txt)"></span><br><span data-t="h1b"></span></h1>
    <p class="lead" data-t="lead"></p>
    <div class="kicker" data-t="modes"></div>
    <div class="grid">
      <div class="card" style="--c:var(--blue)" onclick="go('test')"><span class="num">01</span><b data-t="mTest"></b><small data-t="mTestS"></small><br><span class="tag">READY</span></div>
      <div class="card" style="--c:var(--red)" onclick="go('attack')"><span class="num">02</span><b data-t="mAtk"></b><small data-t="mAtkS"></small><br><span class="tag" data-t="live"></span></div>
      <div class="card" style="--c:var(--yellow)" onclick="go('duck')"><span class="num">03</span><b data-t="mDuck"></b><small data-t="mDuckS"></small><br><span class="tag" data-t="live"></span></div>
      <div class="card" style="--c:var(--cyan)" onclick="go('sensor')"><span class="num">04</span><b data-t="mSens"></b><small data-t="mSensS"></small><br><span class="tag" data-t="live"></span></div>
    </div>
  </section>

  <!-- ===== MODE TEST ===== -->
  <section id="v-test" class="view">
    <div class="grid">
      <div class="card k-start" style="--c:var(--green)" onclick="cmd('start')"><b data-t="start"></b><small data-t="startS"></small></div>
      <div class="card k-walk" style="--c:var(--blue)" onclick="walk()"><b data-t="walk"></b><small data-t="walkS"></small>
        <div class="cycles" onclick="event.stopPropagation()"><button class="mini" onclick="cyc(-1)">-</button><span class="cyc">5</span><button class="mini" onclick="cyc(1)">+</button></div></div>
      <div class="card k-stop" style="--c:var(--orange)" onclick="cmd('stop')"><b data-t="stop"></b><small data-t="stopS"></small></div>
      <div class="card k-neutral" style="--c:var(--yellow)" onclick="cmd('neutral')"><b data-t="neutral"></b><small data-t="neutralS"></small></div>
      <div class="card flat wide k-end" onclick="cmd('end')"><b data-t="end"></b><small data-t="endS"></small></div>
    </div>
  </section>

  <!-- ===== MODE ATTAQUE ===== -->
  <section id="v-attack" class="view">
    <div class="grid">
      <div class="card big wide k-attack" style="--c:var(--red)" onclick="cmd('attack')"><b data-t="attack"></b><small data-t="attackS"></small></div>
      <div class="card k-neutral" style="--c:var(--yellow)" onclick="cmd('neutral')"><b data-t="neutral"></b><small data-t="neutralS"></small></div>
      <div class="card flat k-end" onclick="cmd('end')"><b data-t="end"></b></div>
    </div>
  </section>

  <!-- ===== MODE CANARD ===== -->
  <section id="v-duck" class="view">
    <div class="grid">
      <div class="card big wide k-duck" style="--c:var(--yellow)" onclick="cmd('duck')"><b data-t="duck"></b><small data-t="duckS"></small></div>
      <div class="card wide k-duckatk" style="--c:var(--red)" onclick="cmd('duckattack')"><b data-t="duckAtk"></b><small data-t="duckAtkS"></small></div>
      <div class="card wide" style="--c:var(--yellow)" onclick="cmd('quack')"><b data-t="quack"></b><small data-t="quackS"></small></div>
      <div class="card k-neutral" style="--c:var(--yellow)" onclick="cmd('neutral')"><b data-t="neutral"></b><small data-t="neutralS"></small></div>
      <div class="card flat k-end" onclick="cmd('end')"><b data-t="end"></b></div>
    </div>
  </section>

  <!-- ===== MODE CAPTEUR ===== -->
  <section id="v-sensor" class="view">
    <div class="dist"><div class="v" id="dVal">--</div><div class="u">CM</div><div class="badge" id="dBadge" data-t="noSig"></div></div>
    <div class="row"><span class="kicker" data-t="thresh"></span><span class="val"><span id="thVal">40</span> cm</span></div>
    <input type="range" id="thRange" min="10" max="100" step="5" value="40" oninput="thVal.textContent=this.value" onchange="setp('dist',this.value)">
    <div class="grid">
      <div class="card k-start" style="--c:var(--green)" onclick="cmd('start')"><b data-t="start"></b><small data-t="startS"></small></div>
      <div class="card k-walk" style="--c:var(--blue)" onclick="walk()"><b data-t="walk"></b><small data-t="walkS"></small>
        <div class="cycles" onclick="event.stopPropagation()"><button class="mini" onclick="cyc(-1)">-</button><span class="cyc">5</span><button class="mini" onclick="cyc(1)">+</button></div></div>
      <div class="card wide k-neutral" style="--c:var(--yellow)" onclick="cmd('neutral')"><b data-t="neutral"></b><small data-t="neutralS"></small></div>
      <div class="card flat wide k-end" onclick="cmd('end')"><b data-t="end"></b><small data-t="endS"></small></div>
    </div>
  </section>
</main>

<div class="estopbar" id="estopBar" style="display:none">
  <div class="estop" id="estop"><div class="fill" id="estopFill"></div><b data-t="estop"></b><small data-t="hold"></small></div>
</div>
<div class="vol" id="volBar">
  <span>&#128264;</span>
  <input type="range" id="volRange" min="0" max="30" value="20" oninput="volVal.textContent=this.value" onchange="setp('volume',this.value)">
  <span id="volVal">20</span>
</div>
<footer><span id="foot">BRAT_ROBOT &middot; 192.168.4.1</span><span>&mdash;</span></footer>

<script>
var T={
fr:{modes:"Modes",kick:"BRAT - Contrôle robot",h1a:"On fait quoi",h1b:"alors ?",lead:"Choisissez un mode et prenez le contrôle de BRAT.",
mTest:"Mode Test",mTestS:"Contrôle manuel",mAtk:"Attaque",mAtkS:"Séquence coup de tête",mDuck:"Mode Canard",mDuckS:"Prendre la pose",
mSens:"Capteur",mSensS:"Détection obstacle",live:"EN DIRECT",start:"Démarrer",startS:"Armer les servos",walk:"Marcher",walkS:"Définir cycles",
stop:"Arrêter",stopS:"Finir + neutre",neutral:"Neutre",neutralS:"Retour à la posture",end:"Fin",endS:"Désarmer les servos",
attack:"Attaque !",attackS:"Accroupi puis coup de tête",duck:"Devenir le Canard",duckS:"Arme si besoin - prend la pose",
duckAtk:"Attaque Canard",duckAtkS:"Coup de tête depuis pose canard",quack:"Coin !",quackS:"Jouer le son canard",
noSig:"AUCUN SIGNAL",free:"VOIE LIBRE",obst:"OBSTACLE",thresh:"Seuil d'arrêt",estop:"ARRÊT D'URGENCE",hold:"Maintenir pour activer",
reset:"RÉINITIALISER",resetS:"Sortir de l'arrêt d'urgence",fTest:"Mode Test",fAttack:"Mode Attaque",fDuck:"Mode Canard",fSensor:"Mode Capteur"},
en:{modes:"Modes",kick:"BRAT - Robot control",h1a:"So, what are",h1b:"we doing?",lead:"Pick a mode and take control of BRAT.",
mTest:"Test Mode",mTestS:"Manual control",mAtk:"Attack",mAtkS:"Headbutt sequence",mDuck:"Duck Mode",mDuckS:"Strike the pose",
mSens:"Sensor",mSensS:"Obstacle detection",live:"LIVE",start:"Start",startS:"Arm servos",walk:"Walk",walkS:"Set cycles",
stop:"Stop",stopS:"Finish + neutral",neutral:"Neutral",neutralS:"Return to stance",end:"End",endS:"Disarm servos",
attack:"Attack!",attackS:"Crouch then headbutt",duck:"Become the Duck",duckS:"Arms if needed - takes the pose",
duckAtk:"Duck Attack",duckAtkS:"Headbutt from duck pose",quack:"Quack!",quackS:"Play the duck sound",
noSig:"NO SIGNAL",free:"PATH CLEAR",obst:"OBSTACLE",thresh:"Stop threshold",estop:"EMERGENCY STOP",hold:"Hold to activate",
reset:"RESET",resetS:"Leave emergency stop",fTest:"Test Mode",fAttack:"Attack Mode",fDuck:"Duck Mode",fSensor:"Sensor Mode"}};

var lang="fr",view="home",cycles=5,st={state:"IDLE",armed:false,neutral:false,dist:-1,distThresh:40,volume:20,sensor:false},online=false,slidersInit=false;
function $(id){return document.getElementById(id)}
function save(k,v){try{localStorage.setItem(k,v)}catch(e){}}
function load(k){try{return localStorage.getItem(k)}catch(e){return null}}

function applyLang(){
  var d=T[lang];
  document.querySelectorAll("[data-t]").forEach(function(el){var k=el.getAttribute("data-t");if(d[k]!==undefined)el.textContent=d[k];});
  $("btLang").textContent=(lang=="fr")?"EN":"FR";
  document.documentElement.lang=lang;
  render();
}
function toggleLang(){lang=(lang=="fr")?"en":"fr";save("lang",lang);applyLang()}
function toggleTheme(){document.body.classList.toggle("light");save("theme",document.body.classList.contains("light")?"light":"dark")}

function go(v){
  // le capteur ne tourne que dans le mode Capteur
  if(v=="sensor"&&view!="sensor")cmd("sensoron");
  if(view=="sensor"&&v!="sensor")cmd("sensoroff");
  view=v;
  document.querySelectorAll(".view").forEach(function(s){s.classList.remove("act")});
  $("v-"+v).classList.add("act");
  var home=(v=="home");
  $("hdHome").style.display=home?"":"none";$("hdBack").style.display=home?"none":"";
  $("pState").style.display=home?"none":"";$("btTheme").style.display=home?"":"none";$("btLang").style.display=home?"":"none";
  $("estopBar").style.display=home?"none":"";$("volBar").style.display=home?"":"none";
  render();
}

function cyc(d){cycles=Math.max(1,Math.min(20,cycles+d));document.querySelectorAll(".cyc").forEach(function(e){e.textContent=cycles})}
function walk(){cmd("walk="+cycles)}

function req(url){
  var c=new AbortController();var t=setTimeout(function(){c.abort()},1500);
  return fetch(url,{signal:c.signal,cache:"no-store"}).then(function(r){clearTimeout(t);return r.json()})
  .then(function(j){online=true;st=j;render();return j})
  .catch(function(){online=false;render()});
}
function cmd(c){return req("/cmd?c="+encodeURIComponent(c))}
function setp(k,v){return req("/set?"+k+"="+encodeURIComponent(v))}
function poll(){req("/status")}

function lock(cls,ok){document.querySelectorAll("."+cls).forEach(function(e){e.classList.toggle("dis",!ok)})}

function render(){
  var d=T[lang],s=st.state,es=(s=="ESTOP"),idle=(s=="IDLE"),moving=(s=="WALKING"||s=="STOPPING");
  var n=$("pNet");n.textContent=online?"ONLINE":"OFFLINE";n.className="pill"+(online?" on":"");
  var p=$("pState");p.textContent=s;p.className="pill"+(s=="WALKING"?" walk":s=="STOPPING"?" stop":es?" estop":"");
  // verrouillage des boutons selon l'etat du robot
  lock("k-start",online&&!es&&!st.armed);
  lock("k-walk",online&&!es&&st.armed&&st.neutral&&idle);
  lock("k-stop",online&&!es&&s=="WALKING");
  lock("k-neutral",online&&!es&&st.armed&&idle);
  lock("k-end",online&&!es&&st.armed&&idle);
  lock("k-attack",online&&!es&&!moving);
  lock("k-duck",online&&!es&&!moving);
  lock("k-duckatk",online&&!es&&!moving);
  // arret d'urgence / reinitialisation
  var e=$("estop");e.classList.toggle("reset",es);
  e.querySelector("b").textContent=es?d.reset:d.estop;e.querySelector("small").textContent=es?d.resetS:d.hold;
  // capteur
  var dv=st.dist,b=$("dBadge");
  if(!online||!st.sensor||dv<=0){$("dVal").textContent="--";b.textContent=d.noSig;b.className="badge"}
  else{$("dVal").textContent=dv;var ob=(dv<=st.distThresh);b.textContent=ob?d.obst:d.free;b.className="badge "+(ob?"ko":"ok")}
  // sliders : valeurs du robot au premier contact
  if(online&&!slidersInit){slidersInit=true;
    $("thRange").value=st.distThresh;$("thVal").textContent=st.distThresh;
    $("volRange").value=st.volume;$("volVal").textContent=st.volume}
  var f={home:"",test:d.fTest,attack:d.fAttack,duck:d.fDuck,sensor:d.fSensor}[view];
  $("foot").textContent=view=="home"?"BRAT_ROBOT · 192.168.4.1":f;
}

// ===== arret d'urgence : appui maintenu 800 ms =====
(function(){
  var e=$("estop"),fill=$("estopFill"),timer=null,t0=0,HOLD=800;
  function start(ev){ev.preventDefault();
    if(st.state=="ESTOP"){cmd("reset");return}
    t0=Date.now();
    timer=setInterval(function(){var k=Math.min(1,(Date.now()-t0)/HOLD);fill.style.width=(k*100)+"%";
      if(k>=1){stop();cmd("estop")}},30)}
  function stop(){if(timer){clearInterval(timer);timer=null}fill.style.width="0"}
  e.addEventListener("pointerdown",start);
  e.addEventListener("pointerup",stop);e.addEventListener("pointerleave",stop);e.addEventListener("pointercancel",stop);
})();

if(load("theme")=="light")document.body.classList.add("light");
if(load("lang")=="en")lang="en";
applyLang();go("home");poll();setInterval(poll,700);
</script>
</body>
</html>
)rawliteral";
