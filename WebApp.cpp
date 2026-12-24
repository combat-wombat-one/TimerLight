#include "WebApp.h"
#include "config.h"
#include "Leds.h"
#include "DisplayUI.h"
#include "Inputs.h"
#include <ESP8266WiFi.h>
#include <EEPROM.h>

namespace WebApp {

// ---------------- built-in control page ----------------

static const char INDEX_HTML[] PROGMEM = R"HTMLPAGE(<!DOCTYPE html>
<html><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Timer Light</title>
<style>
 body{font-family:sans-serif;background:#14141e;color:#eee;margin:0;padding:10px}
 h1{font-size:1.1em;color:#0ff;margin:4px 0}
 small{color:#999}
 .card{background:#1e1e2e;border-radius:8px;padding:10px;margin:8px 0}
 .led{border-top:1px solid #333;padding:6px 0}
 .led:first-child{border-top:0}
 .row{margin-top:8px;padding-top:8px;border-top:1px solid #2b2b3d}
 input[type=range]{width:65%;vertical-align:middle}
 input[type=color]{vertical-align:middle;border:0;background:none;width:38px;height:28px;cursor:pointer;padding:0}
 button{background:#39445c;color:#eee;border:0;border-radius:6px;padding:7px 11px;margin:2px;cursor:pointer}
 button.on{background:#0a8a5c}
 input[type=text],input[type=password]{background:#111;color:#eee;border:1px solid #444;border-radius:4px;padding:5px;width:60%}
</style></head><body>
<h1>Timer Light <small id="status">connecting...</small></h1>

<div class="card"><b>Device</b><br>
<button onclick="act('beep',{freq:2200,ms:120})">Beep</button>
<button id="btnTest" onclick="act('test',{})">LED test</button>
<button id="btnScreen" onclick="act('screen',{})">Screen</button>
<button id="btnAuto" onclick="act('autobright',{})">Auto brightness (LDR)</button>
<button onclick="act('reboot',{})">Reboot</button>
<button onclick="if(confirm('Forget stored Wi-Fi?'))act('wifi/clear',{})">Forget Wi-Fi</button>
<br><small>LDR: <span id="ldr">?</span>% &nbsp; Switch: <span id="sw">?</span></small>
</div>

<div class="card"><b>Sleep timer</b> <small id="tleft">Off</small><br>
<button onclick="act('timer',{min:0})">Off</button>
<button onclick="act('timer',{min:1})">1m</button>
<button onclick="act('timer',{min:5})">5m</button>
<button onclick="act('timer',{min:15})">15m</button>
<button onclick="act('timer',{min:30})">30m</button>
<button onclick="act('timer',{min:60})">60m</button>
</div>

<div class="card"><b>Master brightness</b> <span id="bv">255</span><br>
<input type="range" id="bright" min="0" max="255" value="255" oninput="setBright(this.value)">
</div>

<div class="card"><b>LED effects</b><br><span id="effects"></span>
<div class="row">
  <b>Speed</b> <span id="sv">50</span><br>
  <input type="range" id="speed" min="1" max="100" value="50" oninput="setSpeed(this.value)">
  <button id="btnDir" onclick="act('direction',{})">Clockwise</button>
</div>
<div class="row">
  <b>Flash / Effect color</b>
  <input type="color" id="fcol" value="#ffffff" oninput="onFlashCol(this.value)">
  <button onclick="randFlashCol()">Random</button>
  <button onclick="applyColorAll()">Apply to all LEDs</button>
</div>
</div>

<div class="card"><b>Color presets (all LEDs)</b><br><span id="presets"></span></div>

<div class="card" id="leds"><b>LEDs</b></div>

<div class="card"><b>Display pattern</b><br><span id="patterns"></span></div>

<div class="card"><b>Wi-Fi setup</b><br>
SSID <input type="text" id="ssid" placeholder="network name"><br>
Pass <input type="password" id="pass" placeholder="password"><br>
<button onclick="act('wifi',{ssid:document.getElementById('ssid').value,pass:document.getElementById('pass').value})">Save &amp; reboot</button>
<small>then open http://timerlight.local</small>
</div>

<script>
const P=["Status","Color bars","Gray ramp","Red","Green","Blue","White","Checker","RGB wipe"];
const E=["Off","Rainbow","Red/Green Alt","Random Slow","Breathe Random","Orbit Gradient","Warm Candle","Ocean Wave","Aurora","Sparkle Flash","Flash All"];
const C=[
  ["All Off",0,0,0],["Warm White",255,160,60],["Cool White",220,235,255],
  ["Soft Amber",255,110,15],["Coral",255,70,50],["Mint",50,255,140],
  ["Cyan",0,220,255],["Lavender",160,80,255],["Magenta",255,20,160]
];
const N=5;
const $=id=>document.getElementById(id);
let ledTimer=null, spdTimer=null, fcolTimer=null;

function post(ep,params){
  return fetch('/api/'+ep,{method:'POST',body:new URLSearchParams(params||{})});
}
async function act(ep,params){ await post(ep,params); poll(); }

function setBright(v){ $('bv').textContent=v; post('brightness',{value:v}); }

function setSpeed(v){
  $('sv').textContent=v;
  clearTimeout(spdTimer);
  spdTimer=setTimeout(()=>post('speed',{value:v}),80);
}

function hexToRgb(h){
  const n=parseInt(h.slice(1),16);
  return [(n>>16)&255,(n>>8)&255,n&255];
}
function onFlashCol(h){
  clearTimeout(fcolTimer);
  fcolTimer=setTimeout(()=>post('flashcolor',{hex:h}),80);
}
function randFlashCol(){
  const h='#'+Math.floor(Math.random()*16777215).toString(16).padStart(6,'0');
  $('fcol').value=h;
  act('flashcolor',{hex:h});
}
function applyColorAll(){
  const [r,g,b]=hexToRgb($('fcol').value);
  act('led',{led:-1,r:r,g:g,b:b});
}

function onLed(i){
  const r=$('l'+i+'0').value,g=$('l'+i+'1').value,b=$('l'+i+'2').value;
  $('v'+i).textContent='('+r+','+g+','+b+')';
  clearTimeout(ledTimer);
  ledTimer=setTimeout(()=>post('led',{led:i,r:r,g:g,b:b}),100);
}

(function(){
  let h='';
  for(let i=0;i<N;i++){
    h+='<div class="led"><b>LED '+(i+1)+'</b> <span id="v'+i+'">(0,0,0)</span><br>';
    const names=['R','G','B'];
    for(let c=0;c<3;c++)
      h+=names[c]+' <input type="range" id="l'+i+c+'" min="0" max="255" value="0" oninput="onLed('+i+')"><br>';
    h+='</div>';
  }
  $('leds').insertAdjacentHTML('beforeend',h);

  E.forEach((n,i)=>{
    const b=document.createElement('button');
    b.textContent=n; b.id='e'+i;
    b.onclick=()=>act('effect',{e:i});
    $('effects').appendChild(b);
  });

  C.forEach(c=>{
    const b=document.createElement('button');
    b.textContent=c[0];
    b.onclick=()=>act('led',{led:-1,r:c[1],g:c[2],b:c[3]});
    $('presets').appendChild(b);
  });

  P.forEach((n,i)=>{
    const b=document.createElement('button');
    b.textContent=n; b.id='p'+i;
    b.onclick=()=>act('pattern',{p:i});
    $('patterns').appendChild(b);
  });
})();

async function poll(){
  try{
    const s=await (await fetch('/api/state')).json();
    $('status').textContent=s.ip+'  '+s.rssi+' dBm'+(s.wifi?'':' (AP mode)');
    if(document.activeElement!==$('bright')) $('bright').value=s.bright;
    $('bv').textContent=s.bright;
    if(document.activeElement!==$('speed')) $('speed').value=s.speed;
    $('sv').textContent=s.speed;
    if(document.activeElement!==$('fcol')) $('fcol').value=s.fcolor;
    $('btnDir').textContent=s.dir?'Counter-CW':'Clockwise';
    $('btnDir').className=s.dir?'on':'';
    $('btnScreen').className=s.screen?'on':'';
    $('btnScreen').textContent=s.screen?'Screen: ON':'Screen: OFF';
    if(s.timer>0){
      const m=Math.floor(s.timer/60), sec=String(s.timer%60).padStart(2,'0');
      $('tleft').textContent=m+':'+sec+' left';
    }else{
      $('tleft').textContent='Off';
    }
    s.leds.forEach((c,i)=>{
      const ae=document.activeElement;
      if(ae!==$('l'+i+'0') && ae!==$('l'+i+'1') && ae!==$('l'+i+'2')){
        $('l'+i+'0').value=c[0]; $('l'+i+'1').value=c[1]; $('l'+i+'2').value=c[2];
        $('v'+i).textContent='('+c[0]+','+c[1]+','+c[2]+')';
      }
    });
    $('ldr').textContent=s.ldr;
    $('sw').textContent=s.switch?'pressed':'released';
    $('btnTest').className=s.test?'on':'';
    $('btnAuto').className=s.auto?'on':'';
    E.forEach((_,i)=>{ const b=$('e'+i); if(b) b.className=(i===s.effect)?'on':''; });
    P.forEach((_,i)=>{ const b=$('p'+i); if(b) b.className=(i===s.pattern)?'on':''; });
  }catch(e){ $('status').textContent='offline'; }
}
poll(); setInterval(poll,2000);
</script>
</body></html>
)HTMLPAGE";

bool wifiChanged = false;
bool testLedActive = false;
bool autoBright = false;

static bool prevTestActive = false;
static ESP8266WebServer *srv = nullptr;
static char newSsid[33];
static char newPass[64];

// ---------------- credential storage (EEPROM) ----------------

void loadWifi(char *ssid, size_t maxSsid, char *pass, size_t maxPass) {
    ssid[0] = '\0'; pass[0] = '\0';
    if (EEPROM.read(EEPROM_OFF_MAGIC) != EEPROM_MAGIC) return;
    char s[33], p[64];
    EEPROM.get(EEPROM_OFF_SSID, s);
    EEPROM.get(EEPROM_OFF_PASS, p);
    s[32] = '\0'; p[63] = '\0';
    strncpy(ssid, s, maxSsid - 1); ssid[maxSsid - 1] = '\0';
    strncpy(pass, p, maxPass - 1); pass[maxPass - 1] = '\0';
}

void saveWifi() {
    EEPROM.write(EEPROM_OFF_MAGIC, EEPROM_MAGIC);
    EEPROM.put(EEPROM_OFF_SSID, newSsid);
    EEPROM.put(EEPROM_OFF_PASS, newPass);
    EEPROM.commit();
    wifiChanged = true;
}

void clearWifi() {
    EEPROM.write(EEPROM_OFF_MAGIC, 0);
    EEPROM.commit();
    wifiChanged = true;
}

// ---------------- HTTP handlers ----------------

static void sendOk() { srv->send(200, "application/json", "{\"ok\":true}"); }

static void handleRoot() {
    srv->send_P(200, "text/html", INDEX_HTML);
}

static void handleState() {
    uint8_t fr, fg, fb;
    Strip.getFlashColor(fr, fg, fb);
    char hexBuf[8];
    snprintf(hexBuf, sizeof(hexBuf), "#%02x%02x%02x", fr, fg, fb);

    String j;
    j += "{\"ip\":\"";
    j += (WiFi.status() == WL_CONNECTED ? WiFi.localIP() : WiFi.softAPIP()).toString();
    j += "\",\"rssi\":" + String(WiFi.RSSI());
    j += ",\"wifi\":" + String(WiFi.status() == WL_CONNECTED ? 1 : 0);
    j += ",\"bright\":" + String(Strip.brightness());
    j += ",\"pattern\":" + String((int)Display.pattern());
    j += ",\"effect\":" + String((int)Strip.effect());
    j += ",\"speed\":" + String(Strip.speed());
    j += ",\"dir\":" + String(Strip.reverse() ? 1 : 0);
    j += ",\"fcolor\":\"" + String(hexBuf) + "\"";
    j += ",\"timer\":" + String(Strip.timerRemainingSec());
    j += ",\"test\":" + String(testLedActive ? "true" : "false");
    j += ",\"auto\":" + String(autoBright ? "true" : "false");
    j += ",\"ldr\":" + String(Inputs::ldrPercent());
    j += ",\"switch\":" + String(Inputs::switchPressed() ? 1 : 0);
    j += ",\"screen\":" + String(Display.isScreenOn() ? "true" : "false");
    j += ",\"leds\":[";
    for (uint8_t i = 0; i < LED_COUNT; i++) {
        uint8_t r, g, b;
        Strip.getLed(i, r, g, b);
        if (i) j += ",";
        j += "[" + String(r) + "," + String(g) + "," + String(b) + "]";
    }
    j += "]}";
    srv->send(200, "application/json", j);
}

// POST /api/led  led=0..LED_COUNT-1 (-1 = all)  r= g= b=
static void handleLed() {
    Strip.setEffect(EFFECT_NONE);
    testLedActive = false;
    prevTestActive = false;
    int i = srv->arg("led").toInt();
    uint8_t r = (uint8_t)constrain(srv->arg("r").toInt(), 0, 255);
    uint8_t g = (uint8_t)constrain(srv->arg("g").toInt(), 0, 255);
    uint8_t b = (uint8_t)constrain(srv->arg("b").toInt(), 0, 255);
    if (i < 0) Strip.setAll(r, g, b);
    else       Strip.setLed((uint8_t)i, r, g, b);
    sendOk();
}

// POST /api/brightness  value=0..255
static void handleBrightness() {
    Strip.setBrightness((uint8_t)constrain(srv->arg("value").toInt(), 0, 255));
    sendOk();
}

// POST /api/effect  e=0..EFFECT_COUNT-1
static void handleEffect() {
    int e = srv->arg("e").toInt();
    if (e >= EFFECT_NONE && e < EFFECT_COUNT) {
        LedEffect eff = (LedEffect)e;
        Strip.setEffect(eff);
        testLedActive = (eff != EFFECT_NONE);
        prevTestActive = testLedActive;
        if (eff == EFFECT_NONE) Strip.setAll(0, 0, 0);
        sendOk();
    } else {
        srv->send(400, "application/json", "{\"ok\":false}");
    }
}

// POST /api/speed  value=1..100
static void handleSpeed() {
    Strip.setSpeed((uint8_t)constrain(srv->arg("value").toInt(), 1, 100));
    sendOk();
}

// POST /api/direction  [reverse=0|1]
static void handleDirection() {
    if (srv->hasArg("reverse")) Strip.setReverse(srv->arg("reverse").toInt() != 0);
    else                          Strip.setReverse(!Strip.reverse());
    sendOk();
}

// POST /api/flashcolor  hex=#rrggbb  OR  r= g= b=
static void handleFlashColor() {
    if (srv->hasArg("hex")) {
        String h = srv->arg("hex");
        if (h.startsWith("#")) h = h.substring(1);
        uint32_t rgb = (uint32_t)strtol(h.c_str(), nullptr, 16);
        Strip.setFlashColor((uint8_t)((rgb >> 16) & 0xFF),
                            (uint8_t)((rgb >> 8) & 0xFF),
                            (uint8_t)(rgb & 0xFF));
    } else {
        uint8_t r = (uint8_t)constrain(srv->arg("r").toInt(), 0, 255);
        uint8_t g = (uint8_t)constrain(srv->arg("g").toInt(), 0, 255);
        uint8_t b = (uint8_t)constrain(srv->arg("b").toInt(), 0, 255);
        Strip.setFlashColor(r, g, b);
    }
    sendOk();
}

// POST /api/timer  min=0..240
static void handleTimer() {
    uint16_t mins = (uint16_t)constrain(srv->arg("min").toInt(), 0, 240);
    Strip.setTimerMinutes(mins);
    sendOk();
}

// POST /api/pattern  p=0..N
static void handlePattern() {
    int p = srv->arg("p").toInt();
    if (p >= PATTERN_STATUS && p <= PATTERN_RGB_WIPE) {
        Display.setPattern((TestPattern)p);
        Inputs::beep(1200, 40);
        sendOk();
    } else {
        srv->send(400, "application/json", "{\"ok\":false}");
    }
}
// POST /api/screen  [on=0|1]
static void handleScreen() {
    if (srv->hasArg("on")) Display.setScreenOn(srv->arg("on").toInt() != 0);
    else                    Display.toggleScreen();
    sendOk();
}
// POST /api/beep  freq=2000 ms=100
static void handleBeep() {
    Inputs::beep((uint16_t)constrain(srv->arg("freq").toInt(), 0, 8000),
                 (uint16_t)constrain(srv->arg("ms").toInt(), 0, 5000));
    sendOk();
}

// POST /api/test  [active=0|1]  - toggles LED rainbow test
static void handleTest() {
    if (srv->hasArg("active")) testLedActive = srv->arg("active").toInt() != 0;
    else                       testLedActive = !testLedActive;
    prevTestActive = testLedActive;
    if (testLedActive) Strip.setEffect(EFFECT_RAINBOW);
    else {
        Strip.setEffect(EFFECT_NONE);
        Strip.setAll(0, 0, 0);
    }
    sendOk();
}

// POST /api/autobright  [active=0|1]  - toggles LDR-driven brightness
static void handleAutobright() {
    if (srv->hasArg("active")) autoBright = srv->arg("active").toInt() != 0;
    else                       autoBright = !autoBright;
    sendOk();
}

// POST /api/wifi  ssid= pass=
static void handleWifi() {
    strlcpy(newSsid, srv->arg("ssid").c_str(), sizeof(newSsid));
    strlcpy(newPass, srv->arg("pass").c_str(), sizeof(newPass));
    if (newSsid[0] == '\0') {
        srv->send(400, "application/json", "{\"ok\":false}");
        return;
    }
    saveWifi();
    srv->send(200, "application/json", "{\"ok\":true,\"msg\":\"saved, rebooting\"}");
}

// POST /api/wifi/clear
static void handleWifiClear() {
    clearWifi();
    srv->send(200, "application/json", "{\"ok\":true,\"msg\":\"cleared, rebooting\"}");
}

// POST /api/reboot
static void handleReboot() {
    srv->send(200, "application/json", "{\"ok\":true,\"msg\":\"rebooting\"}");
    delay(500);
    ESP.restart();
}

static void handleNotFound() {
    srv->send(404, "application/json", "{\"ok\":false}");
}

// ---------------- registration ----------------

void begin(ESP8266WebServer &server) {
    srv = &server;
    srv->on("/", HTTP_GET, handleRoot);
    srv->on("/api/state", HTTP_GET, handleState);
    srv->on("/api/led", HTTP_POST, handleLed);
    srv->on("/api/brightness", HTTP_POST, handleBrightness);
    srv->on("/api/effect", HTTP_POST, handleEffect);
    srv->on("/api/speed", HTTP_POST, handleSpeed);
    srv->on("/api/direction", HTTP_POST, handleDirection);
    srv->on("/api/flashcolor", HTTP_POST, handleFlashColor);
    srv->on("/api/timer", HTTP_POST, handleTimer);
    srv->on("/api/pattern", HTTP_POST, handlePattern);
    srv->on("/api/beep", HTTP_POST, handleBeep);
    srv->on("/api/test", HTTP_POST, handleTest);
    srv->on("/api/autobright", HTTP_POST, handleAutobright);
    srv->on("/api/wifi", HTTP_POST, handleWifi);
    srv->on("/api/wifi/clear", HTTP_POST, handleWifiClear);
    srv->on("/api/reboot", HTTP_POST, handleReboot);
    srv->on("/api/screen", HTTP_POST, handleScreen);
    srv->onNotFound(handleNotFound);
}

static uint8_t btn2ModeStep = 0;

static void handlePhysicalButtons() {
    // BTN 1: toggle screen on/off
    if (Inputs::btn1JustPressed()) {
        Display.toggleScreen();
        Inputs::beep(Display.isScreenOn() ? 1600 : 1000, 45);
    }

    // BTN 2 (non-tactile): cycle through LED modes + audible confirmation
    if (Inputs::btn2JustPressed()) {
        static const LedEffect cycleEffects[] = {
            EFFECT_NONE,          // step 0: Warm White static
            EFFECT_ORBIT,         // step 1
            EFFECT_BREATHE,       // step 2
            EFFECT_RANDOM_FADE,   // step 3
            EFFECT_ALT_RED_GREEN, // step 4
            EFFECT_SPARKLE_FLASH, // step 5
            EFFECT_FLASH_ALL,     // step 6
            EFFECT_NONE           // step 7: Off
        };
        btn2ModeStep = (uint8_t)((btn2ModeStep + 1) % 8);
        LedEffect next = cycleEffects[btn2ModeStep];

        if (btn2ModeStep == 0) {
            Strip.setEffect(EFFECT_NONE);
            Strip.setAll(255, 160, 60); // Warm White
            testLedActive = false;
            prevTestActive = false;
            Inputs::beep(2400, 45);
        } else if (btn2ModeStep == 7) {
            Strip.setEffect(EFFECT_NONE);
            Strip.setAll(0, 0, 0);
            testLedActive = false;
            prevTestActive = false;
            Inputs::beep(900, 60);
        } else {
            Strip.setEffect(next);
            testLedActive = true;
            prevTestActive = true;
            Inputs::beep(2400, 45);
        }
    }
}

void handleClient() {
    if (srv) srv->handleClient();

    handlePhysicalButtons();

    // Sync if main sketch toggled testLedActive externally
    if (testLedActive != prevTestActive) {
        prevTestActive = testLedActive;
        if (testLedActive && Strip.effect() == EFFECT_NONE) Strip.setEffect(EFFECT_RAINBOW);
        else if (!testLedActive)                            Strip.setEffect(EFFECT_NONE);
    }

    Strip.update();

    // Clear testLedActive if sleep timer expired
    if (testLedActive && Strip.effect() == EFFECT_NONE) {
        testLedActive = false;
        prevTestActive = false;
    }
}
} // namespace WebApp