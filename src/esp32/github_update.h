// ESP32-Teil von github_update.h: die Prüfung läuft in einer eigenen Task, loop() und Taster warten nie darauf.
// Webserver und Prüfung laufen in verschiedenen Tasks, deshalb nur über updInfoJson() und updLatestVersion() lesen.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Update.h>
#include <WiFi.h>
#include "../trust_anchors.h"

#ifndef UPD_REPO
#error "UPD_REPO vor #include \"github_update.h\" definieren"
#endif
#ifndef FW_USER_AGENT
#define FW_USER_AGENT "xtreme-house-firmware"
#endif

struct XhUpdate {
  const char *state = "idle";  // idle | checking | error
  String latest, url, err;
  bool avail = false;
};
static XhUpdate xhUpd;
static SemaphoreHandle_t xhUpdLock = xSemaphoreCreateMutex();
static volatile bool updCheckReq = false, updChecking = false;
static bool updAutoOn = true;
static uint32_t updNextAutoAt = 60000;  // erste Prüfung nach ca. 60 s, danach täglich

// "v0.1.2" / "0.1.2" -> 0x000102; 0 bei Fehler
static uint32_t verNum(const String &v) {
  int a = 0, b = 0, c = 0;
  if (sscanf(v.c_str() + (v.startsWith("v") || v.startsWith("V") ? 1 : 0), "%d.%d.%d", &a, &b, &c) < 2) return 0;
  return ((uint32_t)a << 16) | ((uint32_t)b << 8) | (uint32_t)c;
}

static void updCheck(XhUpdate &r) {
  r.state = "error";
  NetworkClientSecure cli;
  const String pem = String(TA_SECTIGO_E46) + TA_ISRG_X1;
  cli.setCACert(pem.c_str());
  HTTPClient http;
  http.setTimeout(15000);
  http.useHTTP10(true);  // sonst stückweise Übertragung, die der JSON-Leser nicht kennt
  if (!http.begin(cli, "https://api.github.com/repos/" UPD_REPO "/releases/latest")) {
    r.err = "begin";
    return;
  }
  http.setUserAgent(FW_USER_AGENT);
  http.addHeader("Accept", "application/vnd.github+json");
  const int code = http.GET();
  if (code != 200) {
    r.err = String("http ") + code;
    http.end();
    return;
  }
  StaticJsonDocument<256> filter;
  filter["tag_name"] = true;
  filter["assets"][0]["name"] = true;
  filter["assets"][0]["browser_download_url"] = true;
  DynamicJsonDocument doc(2048);
  const DeserializationError e = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
  http.end();
  if (e) {
    r.err = "json";
    return;
  }
  r.latest = doc["tag_name"] | "";
  if (r.latest.startsWith("v")) r.latest = r.latest.substring(1);
  // Zum Aktualisieren nur die App. Das Abbild für den Webinstaller enthält auch den Startbereich
  for (JsonObject a : doc["assets"].as<JsonArray>()) {
    const String n = a["name"] | "";
    if (n.endsWith(".bin") && n.indexOf("factory") < 0) {
      r.url = a["browser_download_url"] | "";
      break;
    }
  }
  r.avail = verNum(r.latest) > verNum(FW_VERSION) && r.url.length() > 0;
  r.state = "idle";
}

static void updTask(void *) {
  {
    XhUpdate r;
    updCheck(r);
    xSemaphoreTake(xhUpdLock, portMAX_DELAY);
    xhUpd = r;
    xSemaphoreGive(xhUpdLock);
    updChecking = false;
  }
  vTaskDelete(nullptr);
}

static String updLatestVersion() {
  xSemaphoreTake(xhUpdLock, portMAX_DELAY);
  const String v = xhUpd.latest;
  xSemaphoreGive(xhUpdLock);
  return v;
}

// Antwort für GET /api/update/info
static String updInfoJson() {
  xSemaphoreTake(xhUpdLock, portMAX_DELAY);
  const String s = String("{\"cur\":\"" FW_VERSION "\",\"latest\":\"") + xhUpd.latest + "\",\"avail\":" + (xhUpd.avail ? "true" : "false") +
                   ",\"st\":\"" + (updChecking || updCheckReq ? "checking" : xhUpd.state) + "\",\"url\":\"" + xhUpd.url + "\",\"err\":\"" + xhUpd.err + "\"}";
  xSemaphoreGive(xhUpdLock);
  return s;
}

// Aus loop() aufrufen
static void updateTick() {
  if (Update.isRunning() || updChecking || WiFi.status() != WL_CONNECTED) return;
  if (updAutoOn && (int32_t)(millis() - updNextAutoAt) >= 0) {
    updNextAutoAt = millis() + 24UL * 3600UL * 1000UL;
    updCheckReq = true;
  }
  if (!updCheckReq) return;
  updChecking = true;
  updCheckReq = false;
  if (xTaskCreate(updTask, "updcheck", 9216, nullptr, 1, nullptr) != pdPASS) updChecking = false;
}
