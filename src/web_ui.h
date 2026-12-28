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
//   function DEV_NAME(c)                   Gerätename, wenn in der Konfiguration c keiner eingetragen ist
//   var DEV_VIEWS = ["relais","status","einst"];   Reiter; "einst" ist die gemeinsame Einstellungsseite,
//                                          "plan" der gemeinsame Zeitplan (week_plan.h, braucht /api/plan)
//   function devRender(v)                  zeichnet einen Reiter (außer "einst") in #view
//   function devEinstCards()               gibt HTML der gerätespezifischen Einstellungskarten zurück
//   function devEinstAfter()               lädt Werte in diese Karten nach dem Zeichnen
// Gemeinsame Helfer: t(k), $(id), esc(s), api(methode, url, body), toast(msg), card(titel, html, offen),
// setBrand(c) mit Konfiguration oder Name, setTimer(fn, ms), restarting(msg), go(view).
//
// Firmware-Routen (alle Geräte): GET /api/update/info, POST /api/update/check,
// POST /api/update (Multipart, Feld "firmware"), POST /api/export, POST /api/import,
// POST /api/reboot.
#pragma once
#include <Arduino.h>
#ifdef ESP32
#include "esp32/http_server.h"
#else
#include <ESPAsyncWebServer.h>
#endif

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

#ifdef ESP32
// Sendet die Seite stückweise direkt aus dem Flash
inline void xhSendUi(XhReq *req, const XhUiPart *parts, size_t n) {
  size_t total = 0;
  for (size_t i = 0; i < n; i++) total += parts[i].len;
  req->send("text/html; charset=utf-8", total, [parts, n](XhReq *q) {
    for (size_t i = 0; i < n; i++)
      if (!q->write(parts[i].data, parts[i].len)) return;
  });
}
#else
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
#endif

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
:root{--bg:#f2f3f5;--card:#ffffff;--text:#16181c;--muted:#6b7079;--line:#e2e4e8;--accent:#0f766e;--accent-ink:#ffffff;--accent-soft:#d9f0ec;--danger:#b42318;--ok:#067647;--shadow:0 1px 2px rgba(16,24,40,.06),0 1px 3px rgba(16,24,40,.08);--r:18px}
html[data-theme="dark"]{--bg:#0d0f12;--card:#171a1f;--text:#f1f3f5;--muted:#9aa1ab;--line:#262a31;--accent:#2dd4bf;--accent-ink:#04211d;--accent-soft:#16332f;--danger:#f97066;--ok:#4ade80;--shadow:none}
@media (prefers-color-scheme:dark){html:not([data-theme="light"]){--bg:#0d0f12;--card:#171a1f;--text:#f1f3f5;--muted:#9aa1ab;--line:#262a31;--accent:#2dd4bf;--accent-ink:#04211d;--accent-soft:#16332f;--danger:#f97066;--ok:#4ade80;--shadow:none}}
*{box-sizing:border-box}
html,body{margin:0;background:var(--bg);color:var(--text);font:16px/1.4 -apple-system,BlinkMacSystemFont,"SF Pro Text","Segoe UI",Roboto,"Helvetica Neue",Arial,sans-serif;-webkit-font-smoothing:antialiased}
.wrap{max-width:820px;margin:0 auto;padding:0 16px 120px}
header{position:sticky;top:0;z-index:5;background:color-mix(in srgb,var(--bg) 88%,transparent);backdrop-filter:saturate(1.6) blur(14px);-webkit-backdrop-filter:saturate(1.6) blur(14px);border-bottom:1px solid var(--line)}
.bar{max-width:820px;margin:0 auto;padding:12px 16px 0;display:flex;align-items:center;gap:12px}
.brand{display:flex;align-items:center;gap:10px;font-weight:650;font-size:18px;letter-spacing:-.01em}
.brand .logo{height:34px;width:auto;display:block}
#brandName{line-height:1.2;min-width:0}
#brandName small{display:block;font-size:12px;font-weight:500;letter-spacing:0;color:var(--muted)}
.spacer{flex:1}
.pill{appearance:none;border:1px solid var(--line);background:var(--card);color:var(--text);border-radius:999px;padding:6px 12px;font:inherit;font-size:14px;cursor:pointer;box-shadow:var(--shadow)}
nav{max-width:820px;margin:0 auto;padding:10px 16px 12px;display:flex;gap:6px;overflow-x:auto;scrollbar-width:none}
nav::-webkit-scrollbar{display:none}
nav a{flex:0 0 auto;text-decoration:none;color:var(--muted);padding:7px 14px;border-radius:999px;font-size:15px;font-weight:550}
nav a.on{background:var(--accent);color:var(--accent-ink)}
@media(max-width:460px){nav{gap:2px;padding-left:12px;padding-right:12px}nav a{padding:7px 10px}}
.seg.days{display:flex;flex-wrap:nowrap}
.seg.days button{flex:1;padding:8px 0}
.seg.days button.on{background:var(--accent);color:var(--accent-ink)}
h1{font-size:28px;letter-spacing:-.02em;margin:22px 4px 4px}
.sub{color:var(--muted);margin:0 4px 18px;font-size:15px}
.banner{margin:14px 0;padding:12px 14px;border-radius:14px;background:var(--accent-soft);color:var(--text);font-size:15px}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(250px,1fr));gap:12px}
.card{background:var(--card);border-radius:var(--r);box-shadow:var(--shadow);border:1px solid var(--line);padding:16px}
.card h3{margin:0;font-size:17px;font-weight:620;letter-spacing:-.01em;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.kind{font-size:13px;color:var(--muted);margin-top:2px}
.row{display:flex;align-items:center;gap:12px}
.state{font-size:14px;color:var(--muted)}
.switch{appearance:none;position:relative;width:52px;height:32px;border-radius:999px;border:0;background:var(--line);cursor:pointer;transition:background .2s;flex:0 0 auto;padding:0}
.switch::after{content:"";position:absolute;top:2px;left:2px;width:28px;height:28px;border-radius:50%;background:#fff;box-shadow:0 1px 3px rgba(0,0,0,.25);transition:transform .2s}
.switch[aria-checked="true"]{background:var(--accent)}
.switch[aria-checked="true"]::after{transform:translateX(20px)}
.switch:disabled{opacity:.5}
.cover{margin-top:14px}
.bar-pos{height:6px;border-radius:99px;background:var(--line);overflow:hidden;margin:12px 0}
.bar-pos>i{display:block;height:100%;background:var(--accent);border-radius:99px;transition:width .4s}
.btns{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px}
.btn{appearance:none;border:1px solid var(--line);background:var(--bg);color:var(--text);border-radius:12px;padding:10px 6px;font:inherit;font-size:15px;font-weight:580;cursor:pointer}
.btn:active{transform:scale(.98)}
.btn.pri{background:var(--accent);color:var(--accent-ink);border-color:transparent}
.btn:disabled{opacity:.5}
details.card{padding:14px 16px}
details.card>summary{cursor:pointer;list-style:none;font-size:17px;font-weight:650;min-height:44px;display:flex;align-items:center;justify-content:space-between;gap:8px}
details.card>summary::-webkit-details-marker{display:none}
details.card>summary::after{content:"+";font-size:22px;color:var(--muted);line-height:1}
details.card[open]>summary::after{content:"\2212"}
details.card[open]>summary{margin-bottom:10px}
.pill.lang{display:inline-flex;align-items:center;gap:6px;min-height:40px}
@media (max-width:600px){.fields{grid-template-columns:1fr}}
.empty{color:var(--muted);padding:30px 6px;text-align:center}
.chan{padding:14px 16px}
.chan-head{display:flex;align-items:center;gap:10px;margin-bottom:10px}
.num{flex:0 0 auto;width:28px;height:28px;border-radius:50%;background:var(--accent-soft);color:var(--accent);font-size:13px;font-weight:700;display:flex;align-items:center;justify-content:center}
.chan.off{opacity:.55}
.seg{display:inline-flex;background:var(--bg);border:1px solid var(--line);border-radius:11px;padding:3px;gap:3px;margin-bottom:10px;flex-wrap:wrap}
.seg button{appearance:none;border:0;background:transparent;color:var(--muted);font:inherit;font-size:14px;font-weight:560;padding:6px 12px;border-radius:8px;cursor:pointer}
.seg button.on{background:var(--card);color:var(--text);box-shadow:var(--shadow)}
.fields{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.fields.one{grid-template-columns:1fr}
label{display:block;font-size:13px;color:var(--muted);margin-bottom:4px;font-weight:550}
input,select{width:100%;font:inherit;font-size:16px;color:var(--text);background:var(--bg);border:1px solid var(--line);border-radius:11px;padding:10px 12px;outline:none;-webkit-appearance:none;appearance:none}
select{background-image:linear-gradient(45deg,transparent 50%,var(--muted) 50%),linear-gradient(135deg,var(--muted) 50%,transparent 50%);background-position:calc(100% - 17px) 55%,calc(100% - 12px) 55%;background-size:5px 5px;background-repeat:no-repeat;padding-right:30px}
input:focus,select:focus{border-color:var(--accent);box-shadow:0 0 0 3px color-mix(in srgb,var(--accent) 22%,transparent)}
.hint{font-size:13px;color:var(--muted);margin-top:6px}
.actions{position:fixed;left:0;right:0;bottom:0;padding:12px 16px calc(12px + env(safe-area-inset-bottom));background:linear-gradient(to top,var(--bg) 70%,transparent)}
.actions .inner{max-width:820px;margin:0 auto}
.primary{appearance:none;width:100%;border:0;border-radius:14px;background:var(--accent);color:var(--accent-ink);font:inherit;font-size:17px;font-weight:620;padding:15px;cursor:pointer;box-shadow:var(--shadow)}
.primary:disabled{opacity:.6}
[hidden]{display:none!important}
.kv{display:grid;grid-template-columns:auto 1fr;gap:0 14px;overflow:hidden}
.kv span{white-space:nowrap}
.kv div{padding:12px 0;border-bottom:1px solid var(--line);font-size:15px}
.kv div:nth-last-child(-n+2){border-bottom:0}
.kv .k{color:var(--muted);padding-right:18px}
.kv .v{text-align:right;font-variant-numeric:tabular-nums;word-break:break-all}
.dot{display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:6px;background:var(--danger);vertical-align:1px}
.dot.ok{background:var(--ok)}
.section{margin-top:22px}
.section>h2{font-size:14px;text-transform:uppercase;letter-spacing:.06em;color:var(--muted);margin:0 6px 8px;font-weight:620}
.stack{display:grid;gap:14px}
.progress{height:8px;border-radius:99px;background:var(--line);overflow:hidden;margin-top:12px}
.progress>i{display:block;height:100%;width:0;background:var(--accent);transition:width .2s}
input[type=file]{padding:10px;font-size:15px}
#toast{position:fixed;left:50%;bottom:90px;transform:translate(-50%,20px);background:var(--text);color:var(--bg);padding:11px 18px;border-radius:999px;font-size:15px;opacity:0;transition:all .25s;pointer-events:none;z-index:9;max-width:90vw;text-align:center}
#toast.show{opacity:1;transform:translate(-50%,0)}
#cover{position:fixed;inset:0;background:var(--bg);display:none;align-items:center;justify-content:center;flex-direction:column;gap:14px;z-index:20;text-align:center;padding:24px}
#cover.show{display:flex}
.spin{width:34px;height:34px;border-radius:50%;border:3px solid var(--line);border-top-color:var(--accent);animation:sp 0.9s linear infinite}
@keyframes sp{to{transform:rotate(360deg)}}
@media (min-width:700px){.fields{gap:12px}}
/* Dimmer- und Gemeinsame Ansichten, im Relais-Design */
.wide{grid-column:1/-1}
.btn{background:var(--accent);color:var(--accent-ink);border:1px solid transparent}
.btn.sec{background:var(--bg);color:var(--text);border:1px solid var(--line)}
.btn.bad{background:var(--danger);color:#fff;border:1px solid transparent}
.btn[hidden]{display:none}
.check{display:flex;align-items:center;gap:10px;color:var(--text);font-size:15px}
.check input{width:auto;margin:0}
input[type=checkbox]{width:auto;accent-color:var(--accent)}
.info{color:var(--muted);font-size:14px;margin:0 0 10px;overflow-wrap:anywhere}
.ch{display:grid;gap:8px;padding:12px 0;border-bottom:1px solid var(--line)}
.ch:last-child{border-bottom:0}
.ch .top{display:grid;grid-template-columns:1fr;gap:8px}
@media (min-width:640px){.ch .top{grid-template-columns:1fr 1fr}}
.ch .ctl{display:flex;gap:10px;align-items:center}
.ch input[type=range]{flex:1;min-width:0;height:36px;accent-color:var(--accent);padding:0}
.ch .pill{min-width:92px;min-height:44px;border-radius:12px;font-size:15px;font-weight:600;padding:0 12px;box-shadow:none}
.ch .pill.on{background:var(--accent);color:var(--accent-ink);border-color:transparent}
.ch .pct{min-width:44px;text-align:right;color:var(--muted);font-size:14px;font-variant-numeric:tabular-nums}
.fld{display:flex;flex-direction:column;gap:4px;min-width:0}
.fld span{color:var(--muted);font-size:13px;font-weight:550}
</style>
</head>
<body>
<header>
  <div class="bar">
    <div class="brand">
)HTML";

static const char XH_P_HEAD4[] PROGMEM = R"HTML(      <span id="brandName"></span>
    </div>
    <div class="spacer"></div>
    <button class="pill lang" id="langBtn" type="button" aria-label="Sprache / Language"><svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true"><circle cx="12" cy="12" r="10"/><path d="M2 12h20M12 2a15 15 0 0 1 0 20M12 2a15 15 0 0 0 0 20"/></svg><span id="langCode">DE</span></button>
    <button class="pill" id="themeBtn" type="button">Auto</button>
  </div>
  <nav id="nav"></nav>
</header>
<main class="wrap" id="view"></main>
<div id="toast"></div>
<div id="cover"><div class="spin"></div><div id="coverText"></div></div>
<script>
(function(){
"use strict";
)HTML";

static const char XH_P_TAIL[] PROGMEM = R"HTML(
var TXC={
de:{auto:"Auto",hell:"Hell",dunkel:"Dunkel",status:"Status",einst:"Einstellungen",sicherung:"Sicherung",firmware:"Firmware",system:"System",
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
 wlSuche:"WLAN suchen",wlLaeuft:"Suche WLANs …",wlKeine:"Keine WLANs gefunden.",wlStark:"stark",wlMittel:"mittel",wlSchwach:"schwach",wlOffen:"offen",
 plan:"Zeitplan",plUhr:"Zeitschaltuhr",plHint:"Läuft im Gerät, auch ohne Home Assistant und ohne WLAN. Nach einem Stromausfall braucht das Gerät einmal WLAN für die Uhrzeit, Verpasstes holt es nicht nach.",plLeer:"Noch keine Schaltzeiten.",plNeu:"Schaltzeit hinzufügen",plZeit:"Uhrzeit",plAkt:"Aktion",plKanal:"Kanal",plWert:"Wert (%)",plWeg:"Löschen",plNaechste:"Nächste Schaltung",plKeine:"keine",plPause:"pausiert",plHeute:"heute",plMorgen:"morgen",plOhneZeit:"Das Gerät kennt die Uhrzeit noch nicht. Bis dahin schaltet der Zeitplan nicht.",plPasst:"Passt nicht zur jetzigen Betriebsart und wird übersprungen.",plTage:"Bitte mindestens einen Wochentag wählen.",plVoll:"Mehr Schaltzeiten passen nicht in das Gerät.",
 plTag:["Mo","Di","Mi","Do","Fr","Sa","So"],plA:{off:"Aus",on:"An",open:"Auf",close:"Zu",pos:"Position",dim:"Helligkeit",send:"Senden"},
 rebootBtn:"Gerät neu starten",rebootHint:"Das Gerät startet neu und ist danach wieder erreichbar."},
en:{auto:"Auto",hell:"Light",dunkel:"Dark",status:"Status",einst:"Settings",sicherung:"Backup",firmware:"Firmware",system:"System",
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
 wlSuche:"Search Wi-Fi",wlLaeuft:"Searching …",wlKeine:"No Wi-Fi networks found.",wlStark:"strong",wlMittel:"medium",wlSchwach:"weak",wlOffen:"open",
 plan:"Schedule",plUhr:"Timer",plHint:"Runs in the device, even without Home Assistant and Wi-Fi. After a power failure the device needs Wi-Fi once to get the time, missed times are not caught up.",plLeer:"No switching times yet.",plNeu:"Add switching time",plZeit:"Time",plAkt:"Action",plKanal:"Channel",plWert:"Value (%)",plWeg:"Delete",plNaechste:"Next switching",plKeine:"none",plPause:"paused",plHeute:"today",plMorgen:"tomorrow",plOhneZeit:"The device does not know the time yet. Until then the schedule does not switch.",plPasst:"Does not fit the current mode and is skipped.",plTage:"Please choose at least one weekday.",plVoll:"The device cannot store more switching times.",
 plTag:["Mon","Tue","Wed","Thu","Fri","Sat","Sun"],plA:{off:"Off",on:"On",open:"Open",close:"Close",pos:"Position",dim:"Brightness",send:"Send"},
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
// Oben steht immer der Produktname aus XH_P_TITLE, darunter der Gerätename. c ist die Konfiguration oder der Name.
// Ohne eigenen Namen liefert DEV_NAME(c) aus dem Gerät den Namen, unter dem Home Assistant es führt.
// Im Tab des Browsers steht der Gerätename vorn, damit man mehrere Module unterscheiden kann
var PRODUCT=document.title;
function setBrand(c){
  var b=$("brandName"),n;
  if(!b)return;
  if(typeof c==="string")c={name:c};
  n=c?String(c.name||"").trim()||(typeof DEV_NAME==="function"&&DEV_NAME(c)):"";
  document.title=n&&PRODUCT.indexOf(n)<0?n+" · "+PRODUCT:PRODUCT;
  b.innerHTML=esc(PRODUCT)+'<small>'+esc(n||"\u00a0")+'</small>';
}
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
  if(view==="einst")renderEinst(); else if(view==="plan")renderPlan(); else devRender(view);
  api("GET","/api/config").then(setBrand).catch(function(){});
  window.scrollTo(0,0);
}

// ---------- WLAN-Suche (wifi_scan.h). ssid und pw sind die Kennungen der beiden Eingabefelder
function wlanSuche(ssid,pw){
  return '<div class="wide"><button class="btn sec" type="button" style="width:100%" data-wl="'+ssid+'">'+esc(t("wlSuche"))+'</button><div id="'+ssid+'L" data-pw="'+pw+'" style="display:grid;gap:6px;margin-top:8px"></div></div>';
}
function wlanStart(b){
  var id=b.dataset.wl,n=0,out=function(h){if($(id+"L"))$(id+"L").innerHTML=h;},hint=function(k){return '<div class="hint">'+esc(t(k))+'</div>';};
  var end=function(h){out(h);b.disabled=false;};
  b.disabled=true;out(hint("wlLaeuft"));
  // Im Setup-Netz reißt die Verbindung beim Suchen kurz ab, deshalb zählen Fehler nur als "noch nicht fertig"
  var ask=function(q){
    api("GET","/api/wifi"+q).catch(function(){return {run:true,lost:true};}).then(function(r){
      if(!$(id+"L"))return;
      if(r.run){if(++n>15)return end(hint("fehler"));return setTimeout(function(){ask(r.lost&&q?q:"");},1500);}
      end(r.nets.length?r.nets.map(function(w){
        return '<button class="btn sec" type="button" data-ws="'+esc(w.s)+'" data-wi="'+id+'" style="display:flex;justify-content:space-between;gap:10px;padding:10px 12px;text-align:left"><span style="overflow:hidden;text-overflow:ellipsis;white-space:nowrap">'+esc(w.s)+'</span><span style="color:var(--muted);font-weight:500;white-space:nowrap">'+
          esc((w.e?"":t("wlOffen")+" · ")+t(w.r>-60?"wlStark":w.r>-75?"wlMittel":"wlSchwach"))+'</span></button>';
      }).join(""):hint("wlKeine"));
    });
  };
  ask("?new=1");
}
document.addEventListener("click",function(e){
  var b=e.target.closest("button[data-wl]"),w=e.target.closest("button[data-ws]"),l;
  if(b)return wlanStart(b);
  if(!w)return;
  l=$(w.dataset.wi+"L");
  $(w.dataset.wi).value=w.dataset.ws;
  $(l.dataset.pw).focus();l.innerHTML="";
});

// ---------- Zeitplan (week_plan.h): Reiter "plan" in DEV_VIEWS, Daten von /api/plan
var PL=null;
function renderPlan(){
  $("view").innerHTML='<h1>'+esc(t("plan"))+'</h1><div id="plHead"></div><div id="plBody"><div class="empty">…</div></div>';
  planLoad(true);
  setTimer(function(){planLoad(false);},10000);
}
function planLoad(all){
  return api("GET","/api/plan").then(function(p){
    if(!$("plHead"))return;
    if(all||!PL)PL=p;else ["on","next","time"].forEach(function(k){PL[k]=p[k];});  // Eingaben beim Nachladen nicht überschreiben
    planHead(p);if(all)planDraw();
  }).catch(function(e){if($("plHead")&&!(e&&e.message==="HTTP 503"))$("plHead").innerHTML='<div class="banner">'+esc(t("offline"))+'</div>';});
}
function planHead(p){
  var x=p.next?p.slots[p.next[0]]:null,c=x&&planCh(x.c),n=!p.on?t("plPause"):!x?t("plKeine"):
    (p.next[1]===0?t("plHeute"):p.next[1]===1?t("plMorgen"):t("plTag")[(p.wd+p.next[1])%7])+" "+x.t+" "+((PL.ch.length>1||x.a==="send")&&c?c.n+" ":"")+(x.a==="send"?"":t("plA")[x.a])+(x.v===undefined?"":" "+x.v+" %");
  $("plHead").innerHTML=(p.time?"":'<div class="banner">'+esc(t("plOhneZeit"))+'</div>')+
    '<div class="card" style="margin:14px 0"><div class="row"><div style="flex:1;min-width:0"><h3>'+esc(t("plUhr"))+'</h3><div class="kind">'+esc(t("plNaechste"))+': '+esc(n)+'</div></div>'+
    '<button class="switch" role="switch" type="button" id="plOn" aria-checked="'+!!p.on+'" aria-label="'+esc(t("plUhr"))+'"></button></div><div class="hint">'+esc(t("plHint"))+'</div></div>';
}
function planCh(c){return PL.ch.filter(function(x){return x.c===c;})[0];}
function planDraw(){
  var h=PL.slots.map(function(x,i){
    var c=planCh(x.c),acts=c?c.a.slice():[],fit=acts.indexOf(x.a)>=0,at=' data-pi="'+i+'" data-pk="';
    if(!fit)acts.push(x.a);
    return '<div class="card'+(x.on?"":" chan off")+'"><div class="row" style="margin-bottom:10px"><div style="flex:1;min-width:0"><label>'+esc(t("plZeit"))+'</label><input type="time" required value="'+esc(x.t)+'"'+at+'t"></div>'+
      '<button class="switch" role="switch" type="button" aria-checked="'+!!x.on+'" aria-label="'+esc(t("plUhr")+" "+x.t)+'"'+at+'on"></button></div>'+
      '<div class="seg days">'+t("plTag").map(function(d,k){return '<button type="button" aria-pressed="'+!!(x.d>>k&1)+'" class="'+(x.d>>k&1?"on":"")+'" data-day="'+k+'"'+at+'d">'+esc(d)+'</button>';}).join("")+'</div>'+
      '<div class="fields">'+(PL.ch.length>1||!c?'<div><label>'+esc(t("plKanal"))+'</label><select'+at+'c">'+PL.ch.concat(c?[]:[{c:x.c,n:x.c}]).map(function(o){return '<option value="'+o.c+'"'+(o.c===x.c?" selected":"")+'>'+esc(o.n)+'</option>';}).join("")+'</select></div>':"")+
      (fit&&x.a==="send"?"":'<div><label>'+esc(t("plAkt"))+'</label><select'+at+'a">'+acts.map(function(a){return '<option value="'+a+'"'+(a===x.a?" selected":"")+'>'+esc(t("plA")[a])+'</option>';}).join("")+'</select></div>')+
      (x.a==="pos"||x.a==="dim"?'<div><label>'+esc(t("plWert"))+'</label><input type="number" min="0" max="100" value="'+x.v+'"'+at+'v"></div>':"")+'</div>'+
      (fit?"":'<div class="hint">'+esc(t("plPasst"))+'</div>')+
      '<div class="btns" style="margin-top:12px;grid-template-columns:1fr"><button class="btn sec" type="button"'+at+'del">'+esc(t("plWeg"))+'</button></div></div>';
  }).join("");
  $("plBody").innerHTML=(h?'<div class="stack">'+h+'</div>':'<div class="empty">'+esc(t("plLeer"))+'</div>')+
    '<div class="btns" style="margin-top:14px;grid-template-columns:1fr 1fr"><button class="btn sec" type="button" id="plAdd">'+esc(t("plNeu"))+'</button><button class="btn" type="button" id="plSave">'+esc(t("speichern"))+'</button></div>';
}
function planSave(b){
  if(PL.slots.some(function(x){return !x.d;}))return toast(t("plTage"));
  if(PL.slots.some(function(x){return !/^\d\d:\d\d$/.test(x.t);}))return toast(t("plZeit")+"?");
  b.disabled=true;
  api("POST","/api/plan",{slots:PL.slots}).then(function(){toast(t("gespeichert"));setTimeout(function(){if($("plHead"))planLoad(true);},700);})
    .catch(function(){toast(t("fehler"));b.disabled=false;});
}
document.addEventListener("click",function(e){
  var b=e.target.closest("button"),k,x;
  if(!b||!PL||view!=="plan")return;
  if(b.id==="plOn"){b.disabled=true;api("POST","/api/plan",{on:!PL.on}).catch(function(){toast(t("fehler"));}).then(function(){setTimeout(function(){planLoad(false);},500);});return;}
  if(b.id==="plSave")return planSave(b);
  if(b.id==="plAdd"){
    if(PL.slots.length>=PL.max)return toast(t("plVoll"));
    if(!PL.ch.length)return toast(t("plKeine"));
    PL.slots.push({on:true,d:31,t:"07:00",c:PL.ch[0].c,a:PL.ch[0].a[0]});return planDraw();
  }
  k=b.dataset.pk;x=PL.slots[+b.dataset.pi];
  if(!k||!x)return;
  if(k==="d")x.d^=1<<+b.dataset.day;
  else if(k==="on")x.on=!x.on;
  else if(k==="del")PL.slots.splice(+b.dataset.pi,1);
  planDraw();
});
document.addEventListener("change",function(e){
  var el=e.target,k=el.dataset&&el.dataset.pk,x=PL&&PL.slots[+(el.dataset||{}).pi],c;
  if(!k||!x)return;
  if(k==="t"){x.t=el.value.slice(0,5);return;}
  if(k==="v"){x.v=el.value=Math.min(100,Math.max(0,Math.round(+el.value||0)));return;}
  if(k==="c"){x.c=+el.value;c=planCh(x.c);if(c&&c.a.indexOf(x.a)<0)x.a=c.a[0];}
  else x.a=el.value;
  if(x.a==="pos"||x.a==="dim"){if(x.v===undefined)x.v=50;}else delete x.v;
  planDraw();
});

// ---------- Einstellungen: gerätespezifische Karten, dann die gemeinsamen
function renderEinst(){
  $("view").innerHTML='<h1>'+esc(t("einst"))+'</h1>'+devEinstCards()+
    card(t("sicherung"),sicherungHtml(),false)+
    card(t("firmware"),updateHtml(),false)+
    card(t("system"),'<div class="btns"><button class="btn bad" id="rebootBtn" type="button">'+esc(t("rebootBtn"))+'</button></div><div class="hint">'+esc(t("rebootHint"))+'</div>',false);
  devEinstAfter();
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
    a.download=(PRODUCT.replace(/\W+/g,"-")||"xh")+"-konfig-"+new Date().toISOString().slice(0,10)+(sec?"-verschluesselt":"")+".json";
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
    if(u.st==="checking"||u.st==="wait")st=t("updPruefe");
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
var THEME=localStorage.getItem("xhtheme")||"auto";
function applyTheme(){
  var r=document.documentElement;
  if(THEME==="auto")r.removeAttribute("data-theme");else r.setAttribute("data-theme",THEME);
  $("themeBtn").textContent=t(THEME==="auto"?"auto":THEME==="light"?"hell":"dunkel");
  var m=document.querySelector('meta[name="theme-color"]');
  if(m)m.content=(THEME==="dark"||(THEME==="auto"&&window.matchMedia&&matchMedia("(prefers-color-scheme: dark)").matches))?"#0d0f12":"#f2f3f5";
  var c=$("langCode");if(c)c.textContent=LANG.toUpperCase();
}
$("themeBtn").addEventListener("click",function(){
  THEME=THEME==="auto"?"light":THEME==="light"?"dark":"auto";
  localStorage.setItem("xhtheme",THEME);
  applyTheme();
});
if(window.matchMedia)matchMedia("(prefers-color-scheme: dark)").addEventListener&&matchMedia("(prefers-color-scheme: dark)").addEventListener("change",applyTheme);
$("langBtn").addEventListener("click",function(){
  LANG=LANG==="de"?"en":"de";
  localStorage.setItem("xhlang",LANG);
  document.documentElement.lang=LANG;
  applyTheme();
  go(view);
});
window.addEventListener("hashchange",function(){go((location.hash||"").slice(1));});

document.documentElement.lang=LANG;
applyTheme();
setBrand(null);  // bis go() den Namen geladen hat
var start=normView((location.hash||"").slice(1));
if(location.hash!=="#"+start)history.replaceState(null,"","#"+start);
go(start);
})();
</script>
</body>
</html>)HTML";
