// Update-Prüfung über GitHub-Releases und Installation der Firmware-.bin.
// Läuft nur aus loop() heraus (kein Blockieren im HTTP-Handler).
#pragma once
#ifdef ESP32
#include "esp32/github_update.h"
#else
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <Updater.h>
#include <ArduinoJson.h>
#include <Ticker.h>
#include <lwip/priv/tcp_priv.h>
#include "trust_anchors.h"

// Vor dem Einbinden in der Firmware setzen: #define UPD_REPO "owner/repo" (GitHub-Repo mit den Releases)
#ifndef UPD_REPO
#error "UPD_REPO vor #include \"github_update.h\" definieren"
#endif
#ifndef FW_USER_AGENT
#define FW_USER_AGENT "xtreme-house-firmware"
#endif

// Zustand, den die Weboberfläche über /api/update/info abfragt.
// Die Installation läuft im Browser: der lädt die .bin von GitHub und schickt sie an /api/update.
static String updState = "idle";   // idle | checking | error | wait (abgebrochen, wird nachgeholt)
static String updLatest = "";      // neueste Version aus dem Release (z. B. 0.1.1)
static String updUrl = "";         // Download-Adresse der .bin
static String updErr = "";
static bool updAvail = false;
static int updPct = 0;
static bool updCheckReq = false;
static bool updAutoOn = true;
static uint32_t updNextAutoAt = 60000;  // erste Prüfung nach ca. 60 s, danach täglich

// Nur RSA: GitHubs ECDSA-Kette braucht seit 26.12.2026 drei P-384-Prüfungen. Das dauert auf dem ESP8266 so lange,
// dass der Verbindungsaufbau abbricht. Die RSA-Ketten enden bei Sectigo R46 oder ISRG X1
static const uint16_t UPD_CIPHERS[] = {BR_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
                                       BR_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256};

// "v0.1.2" / "0.1.2" -> 0x000102 (Major<<16 | Minor<<8 | Patch); 0 bei Fehler
static uint32_t verNum(const String &v) {
  String s = v;
  if (s.startsWith("v") || s.startsWith("V")) s = s.substring(1);
  int a = 0, b = 0, c = 0;
  if (sscanf(s.c_str(), "%d.%d.%d", &a, &b, &c) < 2) return 0;
  return ((uint32_t)a << 16) | ((uint32_t)b << 8) | (uint32_t)c;
}

static void updLog(const char *what) {
  Serial.printf("[update] %s\n", what);
}

static bool updAborted = false;
static WiFiClient *updStream = nullptr;  // gesetzt, solange die Antwort gelesen wird

// Laufende Prüfung abbrechen, z. B. weil gerade ein Taster gedrückt wird. updateTick() holt sie später nach.
// Beendet nur die TCP-Verbindung, für die Bibliothek sieht das aus wie ein Abbruch durch die Gegenstelle.
// Darf bei jedem yield() während der Prüfung aufgerufen werden, auch mehrfach. Ein laufender Rechenschritt der
// Verschlüsselung läuft noch zu Ende
static void updAbort() {
  if (updState != "checking") return;
  updAborted = true;
  if (updStream) updStream->setTimeout(1);
  for (tcp_pcb *p = tcp_active_pcbs; p; p = p->next) {
    if (p->remote_port == 443) {
      tcp_abort(p);
      break;
    }
  }
}

// Während der Prüfung sind nur etwa 7 KB frei, jede Web-Verbindung braucht rund 2 KB. Öffnet ein Browser mehrere
// gleichzeitig, lief der Speicher voll und das Gerät startete neu. Deshalb nimmt der Webserver so lange höchstens
// zwei an. Weitere Anfragen bleiben ohne Antwort, der Browser wiederholt sie von selbst nach einer Sekunde
#ifndef XH_WEB_PORT
#define XH_WEB_PORT 80
#endif
class UpdWebLimit {
 public:
  UpdWebLimit() {
    listener_ = find();
    if (!listener_) return;
    accept_ = listener_->accept;
    backlog_ = listener_->backlog;
    listener_->accept = onAccept;
    limit();
    ticker_.attach_ms(20, limit);
  }
  ~UpdWebLimit() {
    ticker_.detach();
    if (listener_ && find() == listener_ && listener_->accept == onAccept) {
      listener_->accept = accept_;
      listener_->backlog = backlog_;
    }
    listener_ = nullptr;
  }

 private:
  static tcp_pcb_listen *find() {
    for (tcp_pcb_listen *l = tcp_listen_pcbs.listen_pcbs; l; l = l->next)
      if (l->local_port == XH_WEB_PORT) return l;
    return nullptr;
  }
  static void limit() {
    uint8_t open = 0;
    for (tcp_pcb *p = tcp_active_pcbs; p; p = p->next)
      open += p->local_port == XH_WEB_PORT && (p->state == SYN_RCVD || p->state == ESTABLISHED || p->state == CLOSE_WAIT);
    if (listener_) listener_->backlog = open < 2 ? 1 : 0;  // 0: neue Verbindungen übergehen
  }
  static err_t onAccept(void *arg, tcp_pcb *pcb, err_t err) {
    limit();
    return accept_(arg, pcb, err);
  }
  Ticker ticker_;
  static tcp_pcb_listen *listener_;
  static tcp_accept_fn accept_;
  static uint8_t backlog_;
};
tcp_pcb_listen *UpdWebLimit::listener_ = nullptr;
tcp_accept_fn UpdWebLimit::accept_ = nullptr;
uint8_t UpdWebLimit::backlog_ = 0xff;

static bool updCheck() {
  UpdWebLimit webLimit;
  updState = "checking";
  updErr = "";
  updAvail = false;
  updAborted = false;
  // Vor cli anlegen, muss die Verbindung überleben. Danach ist der Speicher wieder frei
  BearSSL::X509List anchors(String(FPSTR(TA_SECTIGO_R46)).c_str());
  anchors.append(String(FPSTR(TA_ISRG_X1)).c_str());
  BearSSL::WiFiClientSecure cli;
  cli.setTrustAnchors(&anchors);
  cli.setCiphers(UPD_CIPHERS, sizeof(UPD_CIPHERS) / sizeof(UPD_CIPHERS[0]));
  cli.setBufferSizes(2048, 1024);
  HTTPClient http;
  http.setTimeout(15000);
  String url = String("https://api.github.com/repos/") + UPD_REPO + "/releases/latest";
  if (!http.begin(cli, url)) { updState = "error"; updErr = "begin"; return false; }
  http.addHeader("User-Agent", FW_USER_AGENT);
  http.addHeader("Accept", "application/vnd.github+json");
  const int code = http.GET();
  if (code != 200) {
    updState = "error";
    updErr = String("http ") + code;
    http.end();
    return false;
  }
  // Nur die benötigten Felder parsen, damit der Speicher reicht
  StaticJsonDocument<256> filter;
  filter["tag_name"] = true;
  filter["assets"][0]["name"] = true;
  filter["assets"][0]["browser_download_url"] = true;
  DynamicJsonDocument doc(1536);
  updStream = &http.getStream();
  DeserializationError e = deserializeJson(doc, *updStream, DeserializationOption::Filter(filter));
  updStream = nullptr;
  http.end();
  if (e) { updState = "error"; updErr = "json"; return false; }

  updLatest = String(doc["tag_name"] | "");
  if (updLatest.startsWith("v")) updLatest = updLatest.substring(1);
  updUrl = "";
  for (JsonObject a : doc["assets"].as<JsonArray>()) {
    String n = String(a["name"] | "");
    if (n.endsWith(".bin")) { updUrl = String(a["browser_download_url"] | ""); break; }
  }
  const uint32_t cur = verNum(FW_VERSION), lat = verNum(updLatest);
  updAvail = lat > cur && updUrl.length() > 0;
  updState = "idle";
  updLog(updAvail ? "neue Version verfügbar" : "aktuell");
  return true;
}

// Aus loop() aufrufen
static void updateTick() {
  if (Update.isRunning()) return;  // nicht während eines Firmware-Uploads
  if (updAutoOn && WiFi.status() == WL_CONNECTED && (int32_t)(millis() - updNextAutoAt) >= 0 &&
      updState != "checking") {
    updNextAutoAt = millis() + 24UL * 3600UL * 1000UL;
    updCheckReq = true;
  }
  if (updCheckReq && updState != "checking") {
    updCheckReq = false;
    if (!updCheck() && updAborted) {  // nachholen, sobald updateTick() wieder aufgerufen wird
      updState = "wait";
      updErr = "";
      updCheckReq = true;
      updLog("abgebrochen, wird nachgeholt");
    }
  }
}
#endif
