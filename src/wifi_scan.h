// WLAN-Suche für die Weboberfläche: GET /api/wifi?new=1 startet sie, GET /api/wifi liefert das Ergebnis.
// Gesucht wird aus loop() heraus und nie gleichzeitig mit der Suche des Verbindungsaufbaus.
//
//   server.on("/api/wifi", HTTP_GET, [](AsyncWebServerRequest *req) { ...Anmeldung prüfen...; xhWifiScanSend(req); });
//   loop(): xhWifiScanTick(frei);   frei = der Verbindungsaufbau sucht gerade nicht selbst
//           Solange xhWifiScanBusy() gilt, darf er nicht damit anfangen. Ein laufender Verbindungsversuch
//           wird abgebrochen, danach muss das Gerät ihn selbst wiederholen
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#ifdef ESP32
#include <WiFi.h>
#else
#include <ESP8266WiFi.h>
#endif

static const uint8_t XH_SCAN_MAX = 16;  // so viele Netze gehen an die Oberfläche, die stärksten zuerst
static volatile bool xhScanWanted = false;
static bool xhScanRuns = false;
static uint32_t xhScanSince = 0, xhScanTry = 0;
static String xhScanResult = "[]";

static bool xhWifiScanBusy() { return xhScanRuns; }
static inline bool xhWifiScanPending() { return xhScanWanted; }  // angefordert oder läuft

static void xhWifiScanCollect(int n) {
  int8_t idx[XH_SCAN_MAX];
  uint8_t cnt = 0;
  if (n > 127) n = 127;
  for (int i = 0; i < n; i++) {
    const String s = WiFi.SSID(i);
    if (!s.length()) continue;  // verstecktes Netz
    bool weaker = false;
    for (uint8_t k = 0; k < cnt && !weaker; k++) {
      if (WiFi.SSID(idx[k]) != s) continue;
      if (WiFi.RSSI(idx[k]) >= WiFi.RSSI(i)) weaker = true;
      else {  // derselbe Name mit stärkerem Zugangspunkt: den schwächeren herausnehmen
        for (uint8_t j = k + 1; j < cnt; j++) idx[j - 1] = idx[j];
        cnt--;
        break;
      }
    }
    if (weaker || (cnt == XH_SCAN_MAX && WiFi.RSSI(idx[cnt - 1]) >= WiFi.RSSI(i))) continue;
    uint8_t k = cnt < XH_SCAN_MAX ? cnt++ : cnt - 1;
    for (; k && WiFi.RSSI(idx[k - 1]) < WiFi.RSSI(i); k--) idx[k] = idx[k - 1];
    idx[k] = (int8_t)i;
  }
  DynamicJsonDocument d(JSON_ARRAY_SIZE(XH_SCAN_MAX) + XH_SCAN_MAX * (JSON_OBJECT_SIZE(3) + 34));
  JsonArray a = d.to<JsonArray>();
  for (uint8_t k = 0; k < cnt; k++) {
    JsonObject o = a.createNestedObject();
    o["s"] = WiFi.SSID(idx[k]);
    o["r"] = WiFi.RSSI(idx[k]);
#ifdef ESP32
    o["e"] = WiFi.encryptionType(idx[k]) != WIFI_AUTH_OPEN;
#else
    o["e"] = WiFi.encryptionType(idx[k]) != ENC_TYPE_NONE;
#endif
  }
  String s;
  serializeJson(d, s);
  xhScanResult = s;
}

static void xhWifiScanStart() {
  xhScanTry = millis();
  WiFi.scanDelete();
  if (WiFi.status() != WL_CONNECTED) {  // während eines Verbindungsversuchs schlägt die Suche fehl
#ifdef ESP32
    WiFi.disconnect();
#else
    wifi_station_disconnect();  // lässt die Zugangsdaten stehen
#endif
  }
#ifdef ESP32
  WiFi.scanNetworks(true, false, false, 120);  // kurz, solange ruht auch die Verbindung
#else
  WiFi.scanNetworks(true);
#endif
}

static void xhWifiScanTick(bool free) {
  if (xhScanRuns) {
    const int n = WiFi.scanComplete();
    if (n < 0 && millis() - xhScanSince < 12000) {
      if (n < -1 && millis() - xhScanTry > 1000) xhWifiScanStart();  // fehlgeschlagen, noch einmal
      return;
    }
    if (n >= 0) xhWifiScanCollect(n);
    WiFi.scanDelete();
    xhScanRuns = xhScanWanted = false;
  } else if (xhScanWanted && free) {
    xhScanRuns = true;
    xhScanSince = millis();
    xhWifiScanStart();
  }
}

template <typename Req>  // AsyncWebServerRequest oder XhReq
static void xhWifiScanSend(Req *req) {
  if (req->hasParam("new")) xhScanWanted = true;
  if (xhScanWanted) return req->send(200, "application/json", "{\"run\":true}");
  req->send(200, "application/json", "{\"run\":false,\"nets\":" + xhScanResult + "}");
}
