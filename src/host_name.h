// Name im Netzwerk (Router und <name>.local) aus dem Gerätenamen, z. B. „Küche Licht“ -> kueche-licht.local.
// Ohne Gerätenamen die Kennung des Moduls, z. B. xh25-32ac2e.
#pragma once
#include <ctype.h>
#include <stdint.h>
#include <string.h>

static const size_t XH_HOST_MAX = 33;  // 32 Zeichen, mehr nimmt der Router nicht

// Nur a-z, 0-9 und Bindestrich, keiner am Rand
static void xhHostSlug(const char *in, char *out, size_t max) {
  size_t n = 0;
  bool dash = false;
  for (; in && *in; in++) {
    const uint8_t c = *in;
    char one[2] = {(char)tolower(c), 0};
    const char *add = c < 128 && isalnum(c) ? one : nullptr;
    if (c == 0xC3 && in[1]) {  // Umlaute in UTF-8
      const uint8_t d = *++in | 0x20;
      add = d == 0xA4 ? "ae" : d == 0xB6 ? "oe" : d == 0xBC ? "ue" : (uint8_t)*in == 0x9F ? "ss" : nullptr;
    }
    if (!add) {
      dash = n > 0;
      continue;
    }
    if (n + dash + strlen(add) >= max) break;
    if (dash) out[n++] = '-';
    dash = false;
    while (*add) out[n++] = *add++;
  }
  out[n] = 0;
}
static void xhHostMake(const char *name, const char *id, char *out) {
  xhHostSlug(name, out, XH_HOST_MAX);
  if (!out[0]) xhHostSlug(id, out, XH_HOST_MAX);
}
// Heißt schon ein anderes Gerät so: Ende der Kennung anhängen, z. B. rollladen-32ac2e
static void xhHostUnique(const char *name, const char *id, char *out) {
  char tail[XH_HOST_MAX];
  xhHostSlug(id, tail, sizeof(tail));
  const size_t l = strlen(tail);
  const char *t = l > 6 ? tail + l - 6 : tail;
  while (*t == '-') t++;
  xhHostSlug(name, out, XH_HOST_MAX - 7);
  if (!out[0]) return xhHostMake("", id, out);
  strcat(out, "-");
  strcat(out, t);
}

#if __has_include(<Arduino.h>) && !defined(XH_HOST_TEST)
#include <Arduino.h>
#ifdef ESP32
#include <ESPmDNS.h>
#include <WiFi.h>
#include <mdns.h>
#else
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#endif

static char xhHost[XH_HOST_MAX] = "";
static bool xhHostUp = false;  // <name>.local läuft

static void xhHostWifi() {
#ifdef ESP32
  WiFi.setHostname(xhHost);
#else
  WiFi.hostname(xhHost);  // meldet sich auch gleich neu beim Router
#endif
}
// In setup(), auf dem ESP32 vor WiFi.mode(), sonst danach und vor dem Verbinden
static void xhHostBegin(const char *name, const char *id) {
  xhHostMake(name, id, xhHost);
  xhHostWifi();
}
#ifndef ESP32
static bool xhHostTaken = false;
#endif
static void xhHostSet(const char *name) {
  strcpy(xhHost, name);
  xhHostWifi();
#ifdef ESP32
  mdns_hostname_set(xhHost);
#else
  MDNS.setHostname(xhHost);
#endif
}
// In jedem loop(). Übernimmt einen neuen Gerätenamen ohne Neustart
static void xhHostTick(const char *name, const char *id) {
  static uint32_t at = 0;
  static char base[XH_HOST_MAX] = "";
#ifndef ESP32  // der ESP32 weicht bei doppelten Namen selbst aus: name-2
  if (xhHostUp) MDNS.update();
  if (xhHostTaken) {
    xhHostTaken = false;
    char other[XH_HOST_MAX];
    xhHostUnique(name, id, other);
    xhHostSet(other);
  }
#endif
  if (millis() - at < 1000 || (!xhHostUp && WiFi.status() != WL_CONNECTED)) return;
  at = millis();
  char want[XH_HOST_MAX];
  xhHostMake(name, id, want);
  if (xhHostUp) {
    if (strcmp(want, base)) xhHostSet(want);
  } else {
    strcpy(xhHost, want);
#ifndef ESP32
    MDNS.setHostProbeResultCallback([](const char *, bool ok) { xhHostTaken = !ok; });
#endif
    xhHostUp = MDNS.begin(xhHost);
    if (xhHostUp) MDNS.addService("http", "tcp", 80);
  }
  strcpy(base, want);
}
#endif
