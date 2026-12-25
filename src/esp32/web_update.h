// ESP32-Teil von web_update.h. Die Datei landet in der zweiten App-Partition. Gestartet wird sie erst, wenn sie
// vollständig ist und zum Chip passt, das prüft esp_ota_end. Ein Abbruch lässt die laufende Firmware unberührt.
#pragma once
#include <Update.h>
#include "http_server.h"
#include "../multipart.h"
#include "../upload_guard.h"

// Die Bibliothek des ESP32 kennt runAsync() nicht und bricht mit abort() ab
struct XhUpdater32 {
  bool isRunning() { return Update.isRunning(); }
  void runAsync(bool) {}
  bool begin(size_t) { return Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH); }
  bool hasError() { return Update.hasError(); }
  size_t write(uint8_t *d, size_t n) { return Update.write(d, n); }
  bool end(bool ok) {
    if (ok) return Update.end(true);
    Update.abort();
    return false;
  }
};
static XhUpdater32 xhUpdater;
static XhUpload<XhUpdater32> xhUpload(xhUpdater);

typedef bool (*XhUpdateAllowed)(XhReq *req, bool antworten);
typedef void (*XhUpdateRestart)();
static XhUpdateAllowed xhUpdateAllowed = nullptr;
static XhUpdateRestart xhUpdateRestart = nullptr;

static esp_err_t xhUpdateHandler(httpd_req_t *r) {
  XhReq req(r);
  if (!xhUpdateAllowed(&req, true)) {
    req.flush();
    return ESP_FAIL;
  }
  const size_t cap = 2048;
  std::unique_ptr<uint8_t[]> buf(new (std::nothrow) uint8_t[cap]);
  XhMultipart part;
  // Nach einem fertigen Upload folgt der Neustart
  const bool ready = !updChecking && !(xhUpload.done && !xhUpload.owner);
  const bool mine = buf && ready && part.begin(req.header("Content-Type").c_str()) && xhUpload.start(r, millis(), 0);
  if (mine && Update.isRunning() && req.hasParam("md5")) Update.setMD5(req.param("md5").c_str());

  // Auch eine abgelehnte Datei zu Ende lesen, sonst sieht der Absender statt der Antwort nur einen Abbruch
  size_t left = r->content_len;
  uint8_t stalls = 0;
  while (buf && left) {
    const size_t used = mine ? part.fill : 0;
    const int n = httpd_req_recv(r, (char *)buf.get() + used, std::min(cap - used, left));
    if (n == HTTPD_SOCK_ERR_TIMEOUT && ++stalls < 3) continue;  // je 5 s
    if (n <= 0) {
      xhUpload.gone(r);
      return ESP_FAIL;
    }
    stalls = 0;
    left -= n;
    if (mine) part.feed(buf.get(), cap, n, [&](uint8_t *d, size_t len) { xhUpload.data(r, millis(), d, len, false); });
  }
  if (mine && part.state == XhMultipart::DONE) xhUpload.data(r, millis(), buf.get(), 0, true);

  const auto result = mine ? xhUpload.finish(r) : ready ? XhUpload<XhUpdater32>::FAILED : XhUpload<XhUpdater32>::BUSY;
  if (result == XhUpload<XhUpdater32>::OK) req.send(200, "application/json", "{\"ok\":true}");
  else if (result == XhUpload<XhUpdater32>::BUSY) req.send(503, "application/json", "{\"ok\":false,\"busy\":true}");
  // z. B. "Not Enough Space", wenn die Firmware nicht in den freien Bereich passt
  else req.send(500, "application/json", String("{\"ok\":false,\"err\":\"") + Update.errorString() + "\"}");
  req.flush();
  if (result == XhUpload<XhUpdater32>::OK) xhUpdateRestart();
  return ESP_FAIL;  // Verbindung schließen
}

static void xhUpdateRoute(httpd_handle_t server, XhUpdateAllowed allowed, XhUpdateRestart restart) {
  xhUpdateAllowed = allowed;
  xhUpdateRestart = restart;
  xhRoute(server, "/api/update", HTTP_POST, xhUpdateHandler, nullptr);
}
