// Update-Prüfung über GitHub-Releases und Installation der Firmware-.bin.
// Läuft nur aus loop() heraus (kein Blockieren im HTTP-Handler).
#pragma once
#ifdef ESP32
#include "esp32/github_update.h"
#else
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <Updater.h>
#include <StackThunk.h>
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

// Während der Prüfung sind je nach Gerät nur 5 bis 7 KB frei, jede Web-Verbindung braucht rund 2 KB. Öffnet ein Browser
// mehrere gleichzeitig, lief der Speicher voll und das Gerät startete neu. Deshalb beginnt die Prüfung erst, wenn keine
// Web-Verbindung offen ist (updateTick), und der Webserver nimmt bis zum Ende nur an, was in den Speicher passt.
// Weitere Anfragen bleiben ohne Antwort, der Browser wiederholt sie von selbst nach etwa einer Sekunde
#ifndef XH_WEB_PORT
#define XH_WEB_PORT 80
#endif
static uint8_t updWebOpen() {
  uint8_t n = 0;
  for (tcp_pcb *p = tcp_active_pcbs; p; p = p->next)
    n += p->local_port == XH_WEB_PORT && (p->state == SYN_RCVD || p->state == ESTABLISHED || p->state == CLOSE_WAIT);
  return n;
}

// Stapel für die Verschlüsselung. Firmware mit Hardware-Timer braucht mehr als die 6200 Byte der Bibliothek und setzt
// vor dem Einbinden #define UPD_TLS_STACK 7200. Er wird vor allem anderen angelegt, ein späterer Tausch hinterließe ein
// Loch, und der Speicher ist dafür zu knapp
static uint32_t *updTlsStack = nullptr;  // nur während der Prüfung gesetzt
#ifdef UPD_TLS_STACK
extern "C" uint32_t stack_thunk_refcnt;
class UpdTlsStack {
 public:
  UpdTlsStack() {
    if (stack_thunk_refcnt) return;
    uint32_t *p = (uint32_t *)malloc(UPD_TLS_STACK);
    if (!p) return;  // dann legt die Bibliothek ihren kleinen an
    for (uint32_t i = 0; i < UPD_TLS_STACK / 4; i++) p[i] = 0xdeadbeef;
    // Selbst eintragen statt stack_thunk_add_ref(): das legt immer einen eigenen an und bricht hart ab, wenn daneben
    // kein Platz mehr ist
    stack_thunk_ptr = updTlsStack = p;
    stack_thunk_top = p + UPD_TLS_STACK / 4 - 1;
    stack_thunk_save = nullptr;
    stack_thunk_refcnt = 1;
  }
  ~UpdTlsStack() {
    if (!updTlsStack) return;
    stack_thunk_del_ref();
    updTlsStack = nullptr;
  }
};

// Nach einem Absturz mit laufendem Hardware-Timer kam ein Gerät nicht mehr hoch und musste stromlos gemacht werden.
// Deshalb den Timer anhalten, bevor die Bibliothek neu startet
extern "C" void custom_crash_callback(struct rst_info *, uint32_t, uint32_t) {
  timer1_disable();
  timer1_detachInterrupt();
}
#endif

// Passen alle großen Stücke der Verschlüsselung in den Speicher? Die Bibliothek prüft das nicht und stürzt sonst ab
static bool updFits() {
#ifdef UPD_TLS_STACK
  const size_t need[] = {UPD_TLS_STACK,
#else
  const size_t need[] = {6200,
#endif
                         sizeof(br_ssl_client_context) + 32, 2048 + 325, 1024 + 85, sizeof(br_x509_minimal_context) + 32, 2000, 2000};
  void *part[sizeof(need) / sizeof(need[0])];
  bool ok = true;
  uint8_t n = 0;
  for (size_t size : need) ok &= (part[n++] = malloc(size)) != nullptr;
  while (n) free(part[--n]);
  return ok;
}

// Erst prüfen, wenn der Webserver kurz Ruhe hat. Browser halten manchmal eine leere Verbindung offen, eine davon wird
// nach 10 s hingenommen
static bool updReady() {
  static uint32_t busySince = 0, quietSince = 0, retryAt = 0;
  if (retryAt && (int32_t)(millis() - retryAt) < 0) return false;
  retryAt = 0;
  const uint8_t open = updWebOpen();
  if (!open) {
    busySince = 0;
    if (!quietSince) quietSince = millis() | 1;
    if ((int32_t)(millis() - quietSince) < 300) return false;
  } else {
    quietSince = 0;
    if (!busySince) busySince = millis() | 1;
    if (open > 1 || (int32_t)(millis() - busySince) < 10000) return false;
  }
  // Reste geschlossener Verbindungen belegen bis zu zwei Minuten lang verstreute Stücke im Speicher
  while (tcp_tw_pcbs) tcp_abort(tcp_tw_pcbs);
  busySince = quietSince = 0;
  if (updFits()) return true;
  retryAt = (millis() + 5000) | 1;
  return false;
}

class UpdWebLimit {
 public:
  UpdWebLimit() {
    tlsTicks_ = 0;
    listener_ = find();
    if (!listener_) return;
    accept_ = listener_->accept;
    backlog_ = listener_->backlog;
    listener_->accept = onAccept;
    limit();
    ticker_.attach_ms(20, tick);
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
  static void tick() {
    // Die Verschlüsselung belegt ihren Speicher erst, wenn die Verbindung zu GitHub steht. Fehlt er dann, stürzt sie ab
    if (tlsTicks_ < 5) {
      for (tcp_pcb *p = tcp_active_pcbs; p; p = p->next) {
        if (p->remote_port == 443 && p->state == ESTABLISHED) {
          tlsTicks_++;
          break;
        }
      }
    }
    limit();
  }
  static void limit() {
    if (!listener_) return;
    const uint8_t open = updWebOpen();
    const uint32_t heap = ESP.getFreeHeap();
    const bool room = tlsTicks_ >= 5 && (open == 0 ? heap > 4500 : open == 1 && heap > 7000);
    listener_->backlog = room ? 1 : 0;  // 0: neue Verbindungen übergehen
  }
  static err_t onAccept(void *arg, tcp_pcb *pcb, err_t err) {
    listener_->backlog = 0;  // die nächste erst, wenn der Speicherbedarf dieser bekannt ist
    return accept_(arg, pcb, err);
  }
  Ticker ticker_;
  static tcp_pcb_listen *listener_;
  static tcp_accept_fn accept_;
  static uint8_t backlog_;
  static uint8_t tlsTicks_;
};
tcp_pcb_listen *UpdWebLimit::listener_ = nullptr;
tcp_accept_fn UpdWebLimit::accept_ = nullptr;
uint8_t UpdWebLimit::backlog_ = 0xff;
uint8_t UpdWebLimit::tlsTicks_ = 0;

static bool updCheck() {
  UpdWebLimit webLimit;
#ifdef UPD_TLS_STACK
  UpdTlsStack tlsStack;  // muss cli überleben
#endif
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
    if (!updReady()) {
      updState = "wait";
      updErr = "";
      return;
    }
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
