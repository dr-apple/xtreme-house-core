// Gemeinsame Weboberfläche aller xtreme-house-Module.
// Der Core gibt Design, Kopfzeile, Reiter, Sprache, Karten sowie die Einstellungen
// Sicherung, Firmware und System vor. Das Gerät liefert nur seine Inhalte.
//
// Benutzung in der ui.h des Geräts:
//   static const char XH_P_TITLE[] PROGMEM = "Gerätename";            Seitentitel (Vorgabe der Kopfzeile)
//   static const char XH_P_HEADEXTRA[] PROGMEM = R"HTML(...)HTML";    z. B. Favicon, sonst ""
//   static const char XH_P_LOGO[] PROGMEM = R"HTML(...)HTML";         Logo in der Kopfzeile, sonst ""
//   static const char XH_P_DEVJS[] PROGMEM = R"HTML(...)HTML";        Gerätecode (siehe unten)
//   static const XhUiPart UI_PARTS[] = XH_UI_PARTS_INIT(XH_P_TITLE, XH_P_HEADEXTRA, XH_P_LOGO, XH_P_DEVJS);
//   static const size_t UI_PARTS_N = sizeof(UI_PARTS) / sizeof(UI_PARTS[0]);
// Die Startseite wird dann mit xhSendUi(req, UI_PARTS, UI_PARTS_N) ausgeliefert.
//
// Der Gerätecode muss liefern:
//   var TXD = {de:{...}, en:{...}};        Texte des Geräts (Schlüssel wie in TXC, plus eigene)
//   var DEV_VIEWS = ["relais","status","einst"];   Reiter; "einst" ist die gemeinsame Einstellungsseite
//   function devRender(v)                  zeichnet einen Reiter (außer "einst") in #view
//   function devEinstCards()               gibt HTML der gerätespezifischen Einstellungskarten zurück
//   function devEinstAfter()               lädt Werte in diese Karten nach dem Zeichnen
// Gemeinsame Helfer: t(k), $(id), esc(s), api(methode, url, body), toast(msg), card(titel, html, offen),
// setBrand(name), setTimer(fn, ms), restarting(msg), go(view).
//
// Firmware-Routen (alle Geräte): GET /api/update/info, POST /api/update/check,
// POST /api/update (Multipart, Feld "firmware"), POST /api/export, POST /api/import,
// POST /api/reboot.
#pragma once
#include <Arduino.h>
#include <ESPAsyncWebServer.h>

// Ein Stück der Seite im Flash (PROGMEM) mit Länge.
struct XhUiPart {
  const char *data;
  size_t len;
};

// Reihenfolge der Teile; Geräte geben nur Titel, Zusatz-Kopf, Logo und Gerätecode an.
#define XH_UI_PARTS_INIT(T, E, L, D) { \
  {XH_P_HEAD1, sizeof(XH_P_HEAD1) - 1}, {T, sizeof(T) - 1}, {XH_P_HEAD2, sizeof(XH_P_HEAD2) - 1}, \
  {E, sizeof(E) - 1}, {XH_P_HEAD3, sizeof(XH_P_HEAD3) - 1}, {L, sizeof(L) - 1}, \
  {XH_P_HEAD4, sizeof(XH_P_HEAD4) - 1}, {D, sizeof(D) - 1}, {XH_P_TAIL, sizeof(XH_P_TAIL) - 1} }

// Sendet die Seite stückweise aus dem Flash, ohne sie komplett in den RAM zu kopieren.
inline void xhSendUi(AsyncWebServerRequest *req, const XhUiPart *parts, size_t n) {
  size_t total = 0;
  for (size_t i = 0; i < n; i++) total += parts[i].len;
  req->send("text/html; charset=utf-8", total,
            [parts, n](uint8_t *buf, size_t maxLen, size_t index) -> size_t {
              size_t pos = index, out = 0;
              for (size_t i = 0; i < n && out < maxLen; i++) {
                if (pos >= parts[i].len) { pos -= parts[i].len; continue; }
                size_t take = parts[i].len - pos;
                if (take > maxLen - out) take = maxLen - out;
                memcpy_P(buf + out, parts[i].data + pos, take);
                out += take;
                pos = 0;
              }
              return out;
            });
}

static const char XH_P_HEAD1[] PROGMEM = R"HTML(<!doctype html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="color-scheme" content="light dark">
<title>)HTML";

static const char XH_P_HEAD2[] PROGMEM = R"HTML(</title>
)HTML";

static const char XH_P_HEAD3[] PROGMEM = R"HTML(<style>
:root{--bg:#f2f3f5;--card:#fff;--text:#16181c;--muted:#6b7079;--line:#e2e4e8;--accent:#0f766e;--ink:#fff;--danger:#b42318;--ok:#067647;--field:#f7f8fa;--soft:rgba(15,118,110,.14)}
@media (prefers-color-scheme:dark){:root{--bg:#0d0f12;--card:#171a1f;--text:#f1f3f5;--muted:#9aa1ab;--line:#262a31;--accent:#2dd4bf;--ink:#0d0f12;--danger:#f97066;--ok:#6ce9a6;--field:#1e2228;--soft:rgba(45,212,191,.16)}}
*{box-sizing:border-box}
html{-webkit-text-size-adjust:100%}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.45 -apple-system,Segoe UI,Roboto,Arial,sans-serif}
[hidden]{display:none!important}
header{position:sticky;top:0;z-index:5;background:var(--card);border-bottom:1px solid var(--line);padding:10px max(16px,env(safe-area-inset-right)) 10px max(16px,env(safe-area-inset-left))}
header .bar{display:flex;align-items:center;gap:10px;max-width:920px;margin:0 auto}
.logo{width:28px;height:28px;border-radius:7px;flex:0 0 auto}
.title{font-weight:650;font-size:18px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}
.spacer{flex:1}
.lang{display:flex;align-items:center;gap:6px;min-height:44px;min-width:44px;padding:0 12px;border:1px solid var(--line);border-radius:12px;background:var(--field);color:var(--text);font:inherit;font-size:14px;font-weight:600;cursor:pointer;flex:0 0 auto}
main{max-width:920px;margin:0 auto;padding:12px max(14px,env(safe-area-inset-left)) 60px}
nav{display:flex;gap:8px;margin:4px 0 14px}
nav a{flex:1;min-height:44px;display:flex;align-items:center;justify-content:center;border:1px solid var(--line);background:var(--card);color:var(--text);border-radius:12px;padding:8px 12px;font-size:15px;font-weight:600;text-decoration:none}
nav a.on{background:var(--accent);color:var(--ink);border-color:var(--accent)}
h1{font-size:20px;margin:6px 4px 12px;font-weight:650}
h3{font-size:16px;margin:0 0 2px;font-weight:650}
.card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:14px 16px;margin-bottom:14px}
.card>h2{font-size:17px;margin:0 0 10px}
details.card>summary{cursor:pointer;list-style:none;font-size:17px;font-weight:650;min-height:44px;display:flex;align-items:center;justify-content:space-between}
details.card>summary::-webkit-details-marker{display:none}
details.card>summary::after{content:"+";font-size:22px;color:var(--muted);line-height:1}
details.card[open]>summary::after{content:"\2212"}
details.card[open]>summary{margin-bottom:10px}
.section{margin-top:22px}
.section>h2{font-size:14px;text-transform:uppercase;letter-spacing:.06em;color:var(--muted);margin:0 6px 8px;font-weight:620}
.stack{display:grid;gap:14px}
.grid{display:grid;gap:12px 14px;grid-template-columns:1fr}
.grid>div{display:flex;flex-direction:column;gap:5px;min-width:0}
.grid.one{grid-template-columns:1fr}
.wide{grid-column:1/-1}
@media (min-width:640px){.grid{grid-template-columns:1fr 1fr}}
label{color:var(--muted);font-size:14px;font-weight:550}
input,select{width:100%;min-height:44px;padding:9px 11px;border:1px solid var(--line);border-radius:11px;background:var(--field);color:var(--text);font:inherit;font-size:16px;outline:none;-webkit-appearance:none;appearance:none;min-width:0}
input[type=checkbox]{width:auto;min-height:0;margin:0;accent-color:var(--accent)}
input[type=file]{padding:8px;font-size:15px}
input[type=range]{min-height:0;padding:0;accent-color:var(--accent)}
select{background-image:linear-gradient(45deg,transparent 50%,var(--muted) 50%),linear-gradient(135deg,var(--muted) 50%,transparent 50%);background-position:calc(100% - 17px) 55%,calc(100% - 12px) 55%;background-size:5px 5px;background-repeat:no-repeat;padding-right:30px}
input:focus,select:focus{border-color:var(--accent);box-shadow:0 0 0 3px var(--soft)}
.check{display:flex;align-items:center;gap:10px;color:var(--text);font-size:15px}
.btns{display:flex;flex-wrap:wrap;gap:10px;margin-top:12px}
.btn{flex:1 1 180px;min-height:46px;background:var(--accent);color:var(--ink);border:0;border-radius:12px;padding:10px 16px;cursor:pointer;font:inherit;font-size:16px;font-weight:620}
.btn:disabled{opacity:.6;cursor:default}
.btn.sec{background:var(--field);color:var(--text);border:1px solid var(--line)}
.btn.bad{background:var(--danger);color:#fff}
.info{color:var(--muted);font-size:14px;margin:0 0 10px;overflow-wrap:anywhere}
.kv{display:grid;grid-template-columns:auto 1fr;gap:0 14px;overflow:hidden}
.kv>div{padding:12px 0;border-bottom:1px solid var(--line);font-size:15px}
.kv>div:nth-last-child(-n+2){border-bottom:0}
.kv .k{color:var(--muted);padding-right:18px}
.kv .v{text-align:right;font-variant-numeric:tabular-nums;word-break:break-all}
.dot{display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:6px;background:var(--danger);vertical-align:1px}
.dot.ok{background:var(--ok)}
.progress{height:8px;border-radius:99px;background:var(--line);overflow:hidden;margin-top:12px}
.progress>i{display:block;height:100%;width:0;background:var(--accent);transition:width .2s}
.banner{background:color-mix(in srgb,var(--danger) 12%,var(--card));border:1px solid color-mix(in srgb,var(--danger) 35%,var(--line));border-radius:12px;padding:10px 12px;margin-bottom:12px;font-size:15px}
.empty{color:var(--muted);text-align:center;padding:28px 10px;font-size:15px}
.hint{font-size:13px;color:var(--muted);margin-top:6px;overflow-wrap:anywhere}
.row{display:flex;align-items:center;gap:12px}
.kind{font-size:13px;color:var(--muted)}
.state{font-size:15px;font-weight:560}
.bar-pos{height:8px;border-radius:99px;background:var(--line);overflow:hidden;margin-top:12px}
.bar-pos>i{display:block;height:100%;background:var(--accent);transition:width .3s}
.switch{position:relative;width:58px;height:34px;border-radius:99px;border:0;background:var(--line);cursor:pointer;flex:0 0 auto;padding:0;transition:background .2s}
.switch::after{content:"";position:absolute;top:3px;left:3px;width:28px;height:28px;border-radius:50%;background:#fff;box-shadow:0 1px 3px rgba(0,0,0,.25);transition:transform .2s}
.switch[aria-checked="true"]{background:var(--accent)}
.switch[aria-checked="true"]::after{transform:translateX(24px)}
.switch:disabled{opacity:.6}
.seg{display:inline-flex;background:var(--bg);border:1px solid var(--line);border-radius:11px;padding:3px;gap:3px;margin-bottom:10px;flex-wrap:wrap}
.seg button{appearance:none;border:0;background:transparent;color:var(--muted);font:inherit;font-size:14px;font-weight:560;padding:6px 12px;border-radius:8px;cursor:pointer;min-height:36px}
.seg button.on{background:var(--card);color:var(--text);box-shadow:0 1px 2px rgba(0,0,0,.08)}
.chan{padding:14px 16px}
.chan-head{display:flex;align-items:center;gap:10px;margin-bottom:10px}
.num{flex:0 0 auto;width:28px;height:28px;border-radius:50%;background:var(--soft);color:var(--accent);font-size:13px;font-weight:700;display:flex;align-items:center;justify-content:center}
.chan.off{opacity:.55}
.fld{display:flex;flex-direction:column;gap:4px;min-width:0}
.fld span{color:var(--muted);font-size:14px}
.ch{display:grid;gap:8px;padding:12px 0;border-bottom:1px solid var(--line)}
.ch:last-child{border-bottom:0}
.ch .top{display:grid;grid-template-columns:1fr;gap:8px}
.ch .ctl{display:flex;gap:10px;align-items:center}
.ch input[type=range]{flex:1;min-width:0;height:36px}
.pill{min-width:92px;min-height:44px;border-radius:12px;border:1px solid var(--line);background:var(--field);color:var(--text);font:inherit;font-weight:600;cursor:pointer;padding:0 12px}
.pill.on{background:var(--accent);color:var(--ink);border-color:var(--accent)}
.pct{min-width:44px;text-align:right;color:var(--muted);font-size:14px;font-variant-numeric:tabular-nums}
@media (min-width:640px){.ch .top{grid-template-columns:1fr 1fr}}
@media (max-width:380px){nav a{font-size:14px;padding:8px 6px}}
#toast{position:fixed;left:50%;bottom:24px;transform:translate(-50%,20px);background:var(--text);color:var(--bg);padding:11px 18px;border-radius:999px;font-size:15px;opacity:0;transition:all .25s;pointer-events:none;z-index:9;max-width:90vw;text-align:center}
#toast.show{opacity:1;transform:translate(-50%,0)}
#cover{position:fixed;inset:0;background:var(--bg);display:none;align-items:center;justify-content:center;flex-direction:column;gap:14px;z-index:20;text-align:center;padding:24px}
#cover.show{display:flex}
.spin{width:34px;height:34px;border-radius:50%;border:3px solid var(--line);border-top-color:var(--accent);animation:sp .9s linear infinite}
@keyframes sp{to{transform:rotate(360deg)}}
</style>
</head>
<body>
<header>
  <div class="bar">
)HTML";

static const char XH_P_HEAD4[] PROGMEM = R"HTML(    <span class="title" id="brandName"></span>
    <div class="spacer"></div>
    <button class="lang" id="langBtn" type="button" aria-label="Sprache / Language"><svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true"><circle cx="12" cy="12" r="10"/><path d="M2 12h20M12 2a15 15 0 0 1 0 20M12 2a15 15 0 0 0 0 20"/></svg><span id="langCode">DE</span></button>
  </div>
</header>
<main>
  <nav id="nav"></nav>
  <section id="view"></section>
</main>
<div id="toast"></div>
<div id="cover"><div class="spin"></div><div id="coverText"></div></div>
<script>
(function(){
"use strict";
)HTML";

static const char XH_P_TAIL[] PROGMEM = R"HTML(
var TXC={
de:{status:"Status",einst:"Einstellungen",sicherung:"Sicherung",firmware:"Firmware",system:"System",
 speichern:"Speichern",gespeichert:"Gespeichert.",fehler:"Fehler. Bitte erneut versuchen.",offline:"Gerät nicht erreichbar",
 neustart:"Gerät startet neu …",neustartHint:"Danach ist die Seite wieder erreichbar.",
 keineDatei:"Bitte eine Datei wählen.",kurzPass:"Das Passwort braucht mindestens 8 Zeichen.",
 passLabel:"Passwort für die Datei",passHint:"Nur für verschlüsselte Sicherungen nötig, mindestens 8 Zeichen.",
 expSec:"Mit WLAN- und MQTT-Passwörtern (verschlüsselt)",expBtn:"Exportieren",impFile:"Sicherungsdatei",impBtn:"Importieren",
 impOk:"Import abgeschlossen.",passFalsch:"Passwort passt nicht zur Datei.",
 updCur:"Installiert",updNew:"Verfügbar",updStatus:"Status",updCheck:"Auf Updates prüfen",updLink:"Release auf GitHub öffnen",
 updGh:"Neue Version von GitHub installieren",updManuell:"Firmware-Datei (.bin) von Hand hochladen",installieren:"Hochladen und installieren",
 hochladen:"Wird installiert …",updateOk:"Update installiert. Das Gerät startet neu.",updateFehler:"Update fehlgeschlagen. Datei prüfen.",
 updPruefe:"Prüfe …",updErrGh:"Prüfung fehlgeschlagen",updVorhanden:"Neue Version verfügbar",updAktuell:"Aktuell",
 rebootBtn:"Gerät neu starten",rebootHint:"Das Gerät startet neu und ist danach wieder erreichbar."},
en:{status:"Status",einst:"Settings",sicherung:"Backup",firmware:"Firmware",system:"System",
 speichern:"Save",gespeichert:"Saved.",fehler:"Error. Please try again.",offline:"Device not reachable",
 neustart:"Device is restarting …",neustartHint:"The page will be available again shortly.",
 keineDatei:"Please choose a file.",kurzPass:"The password needs at least 8 characters.",
 passLabel:"File password",passHint:"Only needed for encrypted backups, at least 8 characters.",
 expSec:"Including Wi-Fi and MQTT passwords (encrypted)",expBtn:"Export",impFile:"Backup file",impBtn:"Import",
 impOk:"Import finished.",passFalsch:"Password does not match the file.",
 updCur:"Installed",updNew:"Available",updStatus:"Status",updCheck:"Check for updates",updLink:"Open release on GitHub",
 updGh:"Install new version from GitHub",updManuell:"Upload firmware file (.bin) manually",installieren:"Upload and install",
 hochladen:"Installing …",updateOk:"Update installed. The device is restarting.",updateFehler:"Update failed. Check the file.",
 updPruefe:"Checking …",updErrGh:"Check failed",updVorhanden:"New version available",updAktuell:"Up to date",
 rebootBtn:"Restart device",rebootHint:"The device restarts and is available again afterwards."}
};

var LANG=localStorage.getItem("xhlang")||((navigator.language||"de").slice(0,2)==="de"?"de":"en");
var view="", timer=null, updUrlNow="";

function t(k){
  var d=TXD[LANG]||TXD.de||{}, c=TXC[LANG]||TXC.de;
  if(d[k]!==undefined)return d[k];
  if(c[k]!==undefined)return c[k];
  return k;
}
function $(id){return document.getElementById(id);}
function esc(s){return String(s==null?"":s).replace(/[&<>"']/g,function(c){return{"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c];});}
function toast(msg){var el=$("toast");el.textContent=msg;el.classList.add("show");clearTimeout(el._t);el._t=setTimeout(function(){el.classList.remove("show");},2600);}
function api(method,url,body){
  var o={method:method,headers:{}};
  if(body!==undefined){o.headers["Content-Type"]="application/json";o.body=JSON.stringify(body);}
  return fetch(url,o).then(function(r){
    if(!r.ok)throw new Error("HTTP "+r.status);
    return r.text().then(function(x){try{return x?JSON.parse(x):{};}catch(e){return {};}});
  });
}
function setBrand(name){var b=$("brandName");if(b)b.textContent=name||document.title;}
function setTimer(fn,ms){clearTimer();timer=setInterval(fn,ms);}
function clearTimer(){if(timer){clearInterval(timer);timer=null;}}
function card(titel,inhalt,offen){
  return '<details class="card"'+(offen?' open':'')+'><summary>'+esc(titel)+'</summary>'+inhalt+'</details>';
}
function normView(v){
  if(v==="konfig"||v==="netz"||v==="update"||v==="sicherung")return "einst";
  return DEV_VIEWS.indexOf(v)>=0?v:DEV_VIEWS[0];
}
function setNav(){
  $("nav").innerHTML=DEV_VIEWS.map(function(v){
    return '<a href="#'+v+'" class="'+(v===view?"on":"")+'">'+esc(t(v))+'</a>';
  }).join("");
  $("langCode").textContent=LANG.toUpperCase();
}
function go(v){
  view=normView(v);
  clearTimer();
  setNav();
  if(view==="einst")renderEinst(); else devRender(view);
  window.scrollTo(0,0);
}

// ---------- Einstellungen: gerätespezifische Karten, dann die gemeinsamen
function renderEinst(){
  $("view").innerHTML='<h1>'+esc(t("einst"))+'</h1>'+devEinstCards()+
    card(t("sicherung"),sicherungHtml(),false)+
    card(t("firmware"),updateHtml(),false)+
    card(t("system"),'<div class="btns"><button class="btn bad" id="rebootBtn" type="button">'+esc(t("rebootBtn"))+'</button></div><div class="hint">'+esc(t("rebootHint"))+'</div>',false);
  devEinstAfter();
  api("GET","/api/config").then(function(c){setBrand(c.name);}).catch(function(){});
  updPoll();
  setTimer(updPoll,2000);
}
function sicherungHtml(){
  return '<div class="stack">'+
    '<div><label for="xpass">'+esc(t("passLabel"))+'</label><input id="xpass" type="password" autocomplete="new-password"><div class="hint">'+esc(t("passHint"))+'</div></div>'+
    '<label class="check"><input id="xsec" type="checkbox"> '+esc(t("expSec"))+'</label>'+
    '<div class="btns" style="margin-top:0"><button class="btn" id="expBtn" type="button">'+esc(t("expBtn"))+'</button></div>'+
    '<div style="border-top:1px solid var(--line);padding-top:14px"><label for="impFile">'+esc(t("impFile"))+'</label><input id="impFile" type="file" accept=".json,application/json"></div>'+
    '<div class="btns" style="margin-top:0"><button class="btn sec" id="impBtn" type="button">'+esc(t("impBtn"))+'</button></div>'+
    '</div>';
}
function updateHtml(){
  return '<div class="kv"><div class="k">'+esc(t("updCur"))+'</div><div class="v" id="uCur">…</div>'+
    '<div class="k">'+esc(t("updNew"))+'</div><div class="v" id="uNew">…</div>'+
    '<div class="k">'+esc(t("updStatus"))+'</div><div class="v" id="uSt">…</div></div>'+
    '<div class="btns"><button class="btn sec" id="uChk" type="button">'+esc(t("updCheck"))+'</button>'+
    '<button class="btn" id="uInst" type="button" hidden>'+esc(t("updGh"))+'</button></div>'+
    '<div class="hint" id="uLinkW" hidden><a id="uLink" href="#" target="_blank" rel="noopener">'+esc(t("updLink"))+'</a></div>'+
    '<div class="stack" style="margin-top:16px"><div><label for="fw">'+esc(t("updManuell"))+'</label><input id="fw" type="file" accept=".bin,application/octet-stream"></div>'+
    '<div class="progress"><i id="pg"></i></div><div class="hint" id="pgt"></div>'+
    '<div class="btns" style="margin-top:0"><button class="btn" id="upBtn" type="button">'+esc(t("installieren"))+'</button></div></div>';
}

// ---------- Sicherung
function doExport(){
  var sec=$("xsec").checked,pass=$("xpass").value;
  if(sec&&pass.length<8){toast(t("kurzPass"));return;}
  api("POST","/api/export",{secrets:sec,pass:pass}).then(function(obj){
    var blob=new Blob([JSON.stringify(obj,null,2)],{type:"application/json"});
    var a=document.createElement("a");
    a.href=URL.createObjectURL(blob);
    a.download=(document.title.replace(/\W+/g,"-")||"xh")+"-konfig-"+new Date().toISOString().slice(0,10)+(sec?"-verschluesselt":"")+".json";
    document.body.appendChild(a);a.click();a.remove();
    setTimeout(function(){URL.revokeObjectURL(a.href);},3000);
  }).catch(function(){toast(t("fehler"));});
}
function doImport(){
  var f=$("impFile").files[0];
  if(!f){toast(t("keineDatei"));return;}
  var rd=new FileReader();
  rd.onload=function(){
    var obj;
    try{obj=JSON.parse(rd.result);}catch(err){toast(t("fehler"));return;}
    if(obj&&typeof obj==="object")obj.pass=$("xpass").value;
    api("POST","/api/import",obj).then(function(r){
      if(r&&r.restart)restarting(t("neustart"));
      else{toast(t("impOk"));go(view);}
    }).catch(function(e){toast(String(e.message).indexOf("403")>=0?t("passFalsch"):t("fehler"));});
  };
  rd.readAsText(f);
}

// ---------- Firmware
function updPoll(){
  if(!$("uCur"))return;
  api("GET","/api/update/info").then(function(u){
    $("uCur").textContent=u.cur||"–";
    $("uNew").textContent=u.latest||"–";
    var st;
    if(u.st==="checking")st=t("updPruefe");
    else if(u.st==="error")st=t("updErrGh")+(u.err?" ("+u.err+")":"");
    else st=u.avail?t("updVorhanden"):t("updAktuell");
    $("uSt").textContent=st;
    $("uChk").disabled=(u.st==="checking");
    updUrlNow=u.url||"";
    $("uLinkW").hidden=!updUrlNow;
    $("uLink").href=updUrlNow||"#";
    $("uInst").hidden=!(u.avail&&updUrlNow);
  }).catch(function(){});
}
function checkUpd(){
  api("POST","/api/update/check").then(function(){setTimeout(updPoll,1500);}).catch(function(){toast(t("fehler"));});
}
function uploadBin(blob,name,btn){
  var fd=new FormData();fd.append("firmware",blob,name);
  var xhr=new XMLHttpRequest();
  xhr.open("POST","/api/update");
  xhr.upload.onprogress=function(ev){if(ev.lengthComputable){var p=Math.round(ev.loaded/ev.total*100);$("pg").style.width=p+"%";$("pgt").textContent=p+" %";}};
  xhr.onload=function(){
    if(xhr.status===200)restarting(t("updateOk"));
    else{toast(t("updateFehler"));btn.disabled=false;}
  };
  xhr.onerror=function(){toast(t("updateFehler"));btn.disabled=false;};
  btn.disabled=true;
  xhr.send(fd);
}
function installFile(){
  var f=$("fw").files[0];
  if(!f){toast(t("keineDatei"));return;}
  uploadBin(f,f.name,$("upBtn"));
}
function installGh(){
  var btn=$("uInst");btn.disabled=true;
  fetch(updUrlNow).then(function(r){if(!r.ok)throw new Error("GitHub "+r.status);return r.blob();})
    .then(function(b){uploadBin(b,"firmware.bin",btn);})
    .catch(function(){toast(t("updateFehler"));btn.disabled=false;});
}
function reboot(){
  api("POST","/api/reboot").then(function(){restarting(t("neustart"));}).catch(function(){toast(t("fehler"));});
}

// ---------- Neustart-Anzeige: wartet, bis das Gerät wieder antwortet
function restarting(m){
  $("cover").classList.add("show");
  $("coverText").innerHTML='<div style="font-size:18px;font-weight:600">'+esc(m)+'</div><div class="hint">'+esc(t("neustartHint"))+'</div>';
  var tries=0;
  var poll=function(){
    tries++;
    fetch("/api/state",{cache:"no-store"}).then(function(r){if(!r.ok)throw 0;location.reload();})
      .catch(function(){if(tries<90)setTimeout(poll,2000);});
  };
  setTimeout(poll,4000);
}

// ---------- Ereignisse
document.addEventListener("click",function(e){
  var id=e.target.id;
  if(id==="expBtn")doExport();
  else if(id==="impBtn")doImport();
  else if(id==="uChk")checkUpd();
  else if(id==="uInst")installGh();
  else if(id==="upBtn")installFile();
  else if(id==="rebootBtn")reboot();
});
$("langBtn").addEventListener("click",function(){
  LANG=LANG==="de"?"en":"de";
  localStorage.setItem("xhlang",LANG);
  document.documentElement.lang=LANG;
  go(view);
});
window.addEventListener("hashchange",function(){go((location.hash||"").slice(1));});

document.documentElement.lang=LANG;
setBrand("");
var start=normView((location.hash||"").slice(1));
if(location.hash!=="#"+start)history.replaceState(null,"","#"+start);
go(start);
})();
</script>
</body>
</html>)HTML";
