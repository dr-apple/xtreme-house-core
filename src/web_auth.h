// Passwortschutz für die Weboberfläche (HTTP Basic, Benutzername beliebig).
// Gespeichert wird nur ein Hash: SHA-256(salt || passwort). Kein Klartext im Gerät.
// Vor dem Einbinden den Webserver (ESP8266: ESPAsyncWebServer, ESP32: web_ui.h) und secure_io.h einbinden.
#pragma once
#include <Arduino.h>
#ifndef ESP32
#include <bearssl/bearssl.h>
#endif

static String xhBase64Decode(const String &in);

struct XhWebAuth {
  uint8_t enabled;    // 0 = offen, 1 = Passwort gesetzt
  uint8_t salt[16];
  uint8_t hash[32];
};

// Hash aus Passwort und Salt berechnen
static void xhPwHash(const String &pw, const uint8_t *salt, uint8_t *out) {
#ifdef ESP32
  xhSha256(salt, 16, (const uint8_t *)pw.c_str(), pw.length(), out);
#else
  br_sha256_context ctx;
  br_sha256_init(&ctx);
  br_sha256_update(&ctx, salt, 16);
  br_sha256_update(&ctx, (const uint8_t *)pw.c_str(), pw.length());
  br_sha256_out(&ctx, out);
#endif
}

// Prüft, ob das Passwort aus dem Authorization-Header stimmt
static bool xhPwMatches(const XhWebAuth &a, const String &pw) {
  uint8_t h[32];
  xhPwHash(pw, a.salt, h);
  uint8_t diff = 0;
  for (int i = 0; i < 32; i++) diff |= h[i] ^ a.hash[i];
  return diff == 0;
}

// true, wenn der Zugriff erlaubt ist (kein Passwort gesetzt oder richtiges Passwort)
template <typename Req>
static bool xhAuthOk(Req *req, const XhWebAuth &a) {
  if (!a.enabled) return true;
  if (!req->hasHeader("Authorization")) return false;
  String v = req->header("Authorization");
  if (!v.startsWith("Basic ")) return false;
  String dec = xhBase64Decode(v.substring(6));
  int colon = dec.indexOf(':');
  if (colon < 0) return false;
  return xhPwMatches(a, dec.substring(colon + 1));
}

// Antwort mit Anmeldeaufforderung des Browsers
template <typename Req>
static void xhAuthChallenge(Req *req) {
#ifdef ESP32
  req->challenge("Anmeldung erforderlich");
#else
  AsyncWebServerResponse *r = req->beginResponse(401, "text/plain", "Anmeldung erforderlich");
  r->addHeader("WWW-Authenticate", "Basic realm=\"xtreme house\"");
  req->send(r);
#endif
}

// Kleine Base64-Dekodierung (Standardalphabet) für den Basic-Header
static String xhBase64Decode(const String &in) {
  static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  String out;
  uint32_t buf = 0;
  int bits = 0;
  for (size_t i = 0; i < in.length(); i++) {
    const char c = in[i];
    if (c == '=') break;
    const char *p = strchr(tbl, c);
    if (!p || c == '\0') continue;
    buf = (buf << 6) | (uint32_t)(p - tbl);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out += (char)((buf >> bits) & 0xFF);
    }
  }
  return out;
}
