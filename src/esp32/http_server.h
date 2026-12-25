// Webserver der ESP32-Module: der von Espressif (esp_http_server). Er beantwortet eine Anfrage nach der anderen und
// braucht damit neben Bluetooth wenig Speicher. Die Anfrage heißt hier XhReq und wird wie in ESPAsyncWebServer benutzt.
#pragma once
#include <Arduino.h>
#include <esp_http_server.h>
#include <functional>

class XhReq {
 public:
  httpd_req_t *const r;
  String body;

  explicit XhReq(httpd_req_t *req) : r(req) {}

  bool hasHeader(const char *name) const { return httpd_req_get_hdr_value_len(r, name) > 0; }
  String header(const char *name) const {
    const size_t n = httpd_req_get_hdr_value_len(r, name);
    if (!n) return String();
    std::unique_ptr<char[]> b(new (std::nothrow) char[n + 1]);
    return b && httpd_req_get_hdr_value_str(r, name, b.get(), n + 1) == ESP_OK ? String(b.get()) : String();
  }
  // Werte aus der Adresse (?name=wert), ohne Umwandlung von %-Zeichen
  bool hasParam(const char *name) const {
    char v[64];
    return query(name, v, sizeof(v));
  }
  String param(const char *name) const {
    char v[64];
    return query(name, v, sizeof(v)) ? String(v) : String();
  }

  // Gesendet wird erst nach dem Handler, damit dabei keine seiner Sperren mehr gehalten wird
  void send(int code, const char *contentType, const String &text) {
    status = code;
    type = contentType;
    answer = text;
    stream = nullptr;
  }
  void send(const char *contentType, size_t len, std::function<void(XhReq *)> fn) {
    status = 200;
    length = len;
    type = contentType;
    stream = fn;
  }
  void challenge(const char *text) {
    send(401, "text/plain; charset=utf-8", text);
    login = true;
  }

  // Mit Länge statt in Stücken, so erkennt der Browser eine abgerissene Seite
  void flush() {
    String h = String("HTTP/1.1 ") + status + (status == 200 ? " OK" : " Error") + "\r\nContent-Type: " + type + "\r\nConnection: close\r\n";
    if (login) h += "WWW-Authenticate: Basic realm=\"xtreme house\"\r\n";
    h += String("Content-Length: ") + (stream ? length : answer.length()) + "\r\n\r\n";
    if (!stream) h += answer;
    if (write(h.c_str(), h.length()) && stream) stream(this);
  }
  bool write(const char *d, size_t n) {
    while (n) {
      const int k = httpd_send(r, d, n);
      if (k <= 0) return false;
      d += k;
      n -= k;
    }
    return true;
  }

  bool readBody(size_t limit) {
    const size_t n = r->content_len;
    if (n > limit) return false;
    std::unique_ptr<char[]> b(new (std::nothrow) char[n + 1]);
    if (!b) return false;
    for (size_t got = 0; got < n;) {
      const int k = httpd_req_recv(r, b.get() + got, n - got);
      if (k <= 0) return false;
      got += k;
    }
    b[n] = 0;
    body = b.get();
    return true;
  }

 private:
  int status = 500;
  const char *type = "text/plain";
  bool login = false;
  String answer;
  size_t length = 0;
  std::function<void(XhReq *)> stream;

  bool query(const char *name, char *v, size_t cap) const {
    const size_t n = httpd_req_get_url_query_len(r);
    if (!n) return false;
    std::unique_ptr<char[]> q(new (std::nothrow) char[n + 1]);
    return q && httpd_req_get_url_query_str(r, q.get(), n + 1) == ESP_OK && httpd_query_key_value(q.get(), name, v, cap) == ESP_OK;
  }
};

typedef void (*XhHandler)(XhReq *req);
static const size_t XH_BODY_MAX = 6144;

static httpd_handle_t xhServerStart(uint16_t maxRoutes) {
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.stack_size = 8192;
  c.max_uri_handlers = maxRoutes;
  // Auch wartende Verbindungen belegen Speicher. Was darüber hinausgeht, versucht der Browser nach einer Sekunde erneut
  c.max_open_sockets = 3;
  c.backlog_conn = 1;
  c.lru_purge_enable = true;  // Browser öffnen Verbindungen auf Vorrat, sie dürfen niemanden aussperren
  c.max_req_hdr_len = 2048;
  httpd_handle_t h = nullptr;
  return httpd_start(&h, &c) == ESP_OK ? h : nullptr;
}

static void xhRoute(httpd_handle_t h, const char *uri, httpd_method_t method, esp_err_t (*fn)(httpd_req_t *), void *ctx) {
  httpd_uri_t u = {};
  u.uri = uri;
  u.method = method;
  u.handler = fn;
  u.user_ctx = ctx;
  if (!h || httpd_register_uri_handler(h, &u) != ESP_OK) log_e("Route %s fehlt", uri);
}

static void xhOn(httpd_handle_t h, const char *uri, httpd_method_t method, XhHandler fn) {
  xhRoute(h, uri, method, [](httpd_req_t *r) -> esp_err_t {
    XhReq req(r);
    const bool ok = !r->content_len || req.readBody(XH_BODY_MAX);
    if (ok) ((XhHandler)r->user_ctx)(&req);
    else req.send(400, "application/json", "{\"ok\":false,\"err\":\"body\"}");
    req.flush();
    // ESP_FAIL heißt hier nur: Verbindung schließen. Bei ESP_OK liest der Server erst den Rest der Anfrage, sonst sähe
    // der Absender statt der Antwort einen Abbruch
    return ok ? ESP_FAIL : ESP_OK;
  }, (void *)fn);
}
