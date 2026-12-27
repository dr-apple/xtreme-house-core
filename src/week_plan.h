// Zeitschaltuhr: Wochenplan mit bis zu XH_PLAN_MAX Schaltzeiten, läuft im Gerät ohne Home Assistant.
// Das Gerät speichert XhPlan (EEPROM), ruft regelmäßig XhPlanClock::tick() auf und führt die fälligen Schaltzeiten aus.
// Web und MQTT benutzen dasselbe JSON:
//   {"on":true,"slots":[{"on":true,"d":31,"t":"06:45","c":1,"a":"open"},{"on":true,"d":96,"t":"08:00","c":1,"a":"pos","v":50}]}
//   d = Wochentage als Bits (1 = Mo … 64 = So), c = Kanal, a = off, on, open, close, pos, dim oder send, v = 0..100 (nur pos und dim)
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <time.h>

static const uint8_t XH_PLAN_MAX = 16;
static const uint32_t XH_PLAN_MAGIC = 0x504C4E31;  // "PLN1"
enum XhPlanAct : uint8_t { XP_OFF, XP_ON, XP_OPEN, XP_CLOSE, XP_POS, XP_DIM, XP_SEND, XP_ACTS };
static const char *const XP_KEY[XP_ACTS] = {"off", "on", "open", "close", "pos", "dim", "send"};

struct XhSlot {
  uint16_t min;  // Minuten seit Mitternacht
  uint8_t days;  // Bit 0 = Montag … Bit 6 = Sonntag
  uint8_t ch;    // ab 1
  uint8_t act;
  uint8_t val;   // 0..100, Bit 7 = Schaltzeit pausiert
};
struct XhPlan {
  uint32_t magic;
  uint8_t on, n;
  uint8_t spare[2];
  XhSlot slot[XH_PLAN_MAX];
};
static_assert(sizeof(XhPlan) == 104, "Zeitplan: Aufbau im EEPROM geändert");

inline bool xhSlotOn(const XhSlot &s) { return !(s.val & 0x80); }
inline uint8_t xhSlotVal(const XhSlot &s) { return s.val & 0x7F; }
inline bool xhActHasVal(uint8_t a) { return a == XP_POS || a == XP_DIM; }

inline bool xhSlotValid(const XhSlot &s, uint8_t channels) {
  return s.min < 1440 && s.days >= 1 && s.days <= 127 && s.ch >= 1 && s.ch <= channels && s.act < XP_ACTS && xhSlotVal(s) <= 100;
}

// Nach dem Lesen aus dem EEPROM: ungültiger Inhalt (neues Gerät, alte Firmware) ergibt einen leeren Plan
inline void xhPlanCheck(XhPlan &p, uint8_t channels) {
  bool ok = p.magic == XH_PLAN_MAGIC && p.on <= 1 && p.n <= XH_PLAN_MAX;
  for (uint8_t i = 0; ok && i < p.n; i++) ok = xhSlotValid(p.slot[i], channels);
  if (ok) return;
  memset(&p, 0, sizeof(p));
  p.magic = XH_PLAN_MAGIC;
  p.on = 1;
}

inline String xhPlanJson(const XhPlan &p) {
  String s = p.on ? "{\"on\":true,\"slots\":[" : "{\"on\":false,\"slots\":[";
  char b[80];
  for (uint8_t i = 0; i < p.n; i++) {
    const XhSlot &x = p.slot[i];
    snprintf(b, sizeof(b), "%s{\"on\":%s,\"d\":%u,\"t\":\"%02u:%02u\",\"c\":%u,\"a\":\"%s\"", i ? "," : "", xhSlotOn(x) ? "true" : "false",
             x.days, x.min / 60, x.min % 60, x.ch, XP_KEY[x.act]);
    s += b;
    if (xhActHasVal(x.act)) {
      snprintf(b, sizeof(b), ",\"v\":%u", xhSlotVal(x));
      s += b;
    }
    s += "}";
  }
  return s + "]}";
}

// Fehlende Felder ("on" oder "slots") bleiben unverändert. false = ungültig, der Plan wird dann nicht angefasst
inline bool xhPlanParse(JsonObjectConst d, XhPlan &plan, uint8_t channels) {
  if (d.isNull() || (!d.containsKey("on") && !d.containsKey("slots"))) return false;
  XhPlan p = plan;
  if (d.containsKey("on")) {
    if (!d["on"].is<bool>()) return false;
    p.on = d["on"].as<bool>() ? 1 : 0;
  }
  if (d.containsKey("slots")) {
    if (!d["slots"].is<JsonArrayConst>()) return false;
    memset(p.slot, 0, sizeof(p.slot));
    p.n = 0;
    for (JsonVariantConst v : d["slots"].as<JsonArrayConst>()) {
      if (p.n >= XH_PLAN_MAX || !v.is<JsonObjectConst>()) return false;
      const char *t = v["t"] | "", *a = v["a"] | "";
      if (strlen(t) != 5 || t[2] != ':') return false;
      for (uint8_t k : {0, 1, 3, 4})
        if (t[k] < '0' || t[k] > '9') return false;
      const int h = (t[0] - '0') * 10 + t[1] - '0', m = (t[3] - '0') * 10 + t[4] - '0';
      const int days = v["d"] | 0, ch = v["c"] | 0;
      if (h > 23 || m > 59 || days < 1 || days > 127 || ch < 1 || ch > channels) return false;
      uint8_t act = 0;
      while (act < XP_ACTS && strcmp(a, XP_KEY[act])) act++;
      if (act == XP_ACTS) return false;
      int val = 0;
      if (xhActHasVal(act)) {
        val = v["v"] | -1;
        if (val < 0 || val > 100) return false;
      }
      XhSlot s = {(uint16_t)(h * 60 + m), (uint8_t)days, (uint8_t)ch, act, (uint8_t)(val | ((v["on"] | true) ? 0 : 0x80))};
      uint8_t k = p.n++;  // nach Uhrzeit einsortieren, gleiche Zeiten behalten ihre Reihenfolge
      for (; k > 0 && p.slot[k - 1].min > s.min; k--) p.slot[k] = p.slot[k - 1];
      p.slot[k] = s;
    }
  }
  plan = p;
  return true;
}

// Ortszeit als durchlaufende Minuten seit dem 1.1.1970, bei der Zeitumstellung springt der Wert
inline int32_t xhLocalMinute(time_t t) {
  const struct tm *l = localtime(&t);
  int y = l->tm_year + 1900;
  const int m = l->tm_mon + 1;
  y -= m <= 2;
  const int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + l->tm_mday - 1;
  const int32_t days = era * 146097L + yoe * 365L + yoe / 4 - yoe / 100 + doy - 719468L;
  return days * 1440L + l->tm_hour * 60 + l->tm_min;
}
inline uint8_t xhWeekday(int32_t localMin) { return (localMin / 1440 + 3) % 7; }  // 0 = Montag

struct XhPlanClock {
  int32_t last = 0;  // zuletzt ausgewertete Ortsminute

  // Ruft fire(slot) für jede fällige Schaltzeit auf, auch wenn loop() einige Minuten nicht dazu kam.
  // Beginnt nach dem Start mit der nächsten Minute: Verpasstes wird nach einem Stromausfall nicht nachgeholt.
  // Sommerzeit: Zeiten in der fehlenden Stunde laufen um 3 Uhr. Winterzeit: die doppelte Stunde zählt nur einmal.
  template <typename F>
  void tick(const XhPlan &p, time_t now, F fire) {
    if (now < 1700000000) return;  // Uhrzeit noch nicht bekannt
    const int32_t cur = xhLocalMinute(now);
    if (!last || cur > last + 75 || cur < last - 75) {  // Start oder Uhr deutlich korrigiert
      last = cur;
      return;
    }
    while (last < cur) {
      last++;
      if (!p.on) continue;
      const uint8_t day = 1 << xhWeekday(last);
      for (uint8_t i = 0; i < p.n; i++)
        if (xhSlotOn(p.slot[i]) && p.slot[i].min == last % 1440 && (p.slot[i].days & day)) fire(p.slot[i]);
    }
  }
};

// Nächste Schaltzeit: Index oder -1, days = Tage ab heute. fits(slot) = passt zur jetzigen Betriebsart
template <typename F>
inline int xhPlanNext(const XhPlan &p, int32_t localMin, uint8_t &days, F fits) {
  int best = -1;
  int32_t bestAt = 0;
  if (!p.on) return -1;
  for (uint8_t i = 0; i < p.n; i++) {
    const XhSlot &s = p.slot[i];
    if (!xhSlotOn(s) || !fits(s)) continue;
    for (uint8_t d = 0; d <= 7; d++) {
      if (!((s.days >> ((xhWeekday(localMin) + d) % 7)) & 1) || (d == 0 && s.min <= localMin % 1440)) continue;
      const int32_t at = d * 1440L + s.min;
      if (best < 0 || at < bestAt) {
        best = i;
        bestAt = at;
        days = d;
      }
      break;
    }
  }
  return best;
}

// Text für Home Assistant, z. B. "morgen 06:45 Auf". what = Kanal und Aktion als Text
template <typename F, typename W>
inline String xhPlanNextText(const XhPlan &p, time_t now, F fits, W what) {
  static const char *const DAY[] = {"Mo", "Di", "Mi", "Do", "Fr", "Sa", "So"};
  if (!p.on) return "pausiert";
  if (now < 1700000000) return "Uhrzeit unbekannt";
  const int32_t lm = xhLocalMinute(now);
  uint8_t d = 0;
  const int i = xhPlanNext(p, lm, d, fits);
  if (i < 0) return "keine";
  char b[24];
  snprintf(b, sizeof(b), "%s %02u:%02u ", d == 0 ? "heute" : d == 1 ? "morgen" : DAY[(xhWeekday(lm) + d) % 7], p.slot[i].min / 60, p.slot[i].min % 60);
  return String(b) + what(p.slot[i]);
}
