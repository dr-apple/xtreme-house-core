// c++ -std=c++17 -Itest/stubs -Isrc -I<ArduinoJson>/src test/test_week_plan.cpp && ./a.out
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 0
#define ARDUINOJSON_ENABLE_ARDUINO_STREAM 0
#define ARDUINOJSON_ENABLE_ARDUINO_PRINT 0
#define ARDUINOJSON_ENABLE_PROGMEM 0
#include "week_plan.h"
#include <cassert>
static int checks = 0;
#define OK(x) do { checks++; if (!(x)) { printf("FEHLER Zeile %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static XhPlan P;
static bool parse(const char *j, uint8_t ch = 2) {
  DynamicJsonDocument d(4096);
  if (deserializeJson(d, j)) return false;
  return xhPlanParse(d.as<JsonObjectConst>(), P, ch);
}
static time_t at(int y, int m, int d, int hh, int mm, int ss = 0, int dst = -1) {
  struct tm t = {}; t.tm_year = y - 1900; t.tm_mon = m - 1; t.tm_mday = d; t.tm_hour = hh; t.tm_min = mm; t.tm_sec = ss; t.tm_isdst = dst;
  return mktime(&t);
}
static int run(XhPlanClock &c, time_t from, time_t to, int step, std::vector<time_t> *when = nullptr) {
  int n = 0;
  for (time_t t = from; t <= to; t += step) c.tick(P, t, [&](const XhSlot &) { n++; if (when) when->push_back(t); });
  return n;
}
int main() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();
  // Leeres und beschädigtes EEPROM
  for (int f : {0x00, 0xFF, 0x5A}) { memset(&P, f, sizeof(P)); xhPlanCheck(P, 2); OK(P.on == 1 && P.n == 0 && P.magic == XH_PLAN_MAGIC); }
  // Lesen, sortieren, wieder ausgeben
  OK(parse(R"({"on":true,"slots":[{"d":96,"t":"08:00","c":1,"a":"pos","v":50},{"on":false,"d":31,"t":"06:45","c":2,"a":"open"}]})"));
  const String j = xhPlanJson(P);
  OK(j == R"({"on":true,"slots":[{"on":false,"d":31,"t":"06:45","c":2,"a":"open"},{"on":true,"d":96,"t":"08:00","c":1,"a":"pos","v":50}]})");
  XhPlan q = P; xhPlanCheck(q, 2); OK(!memcmp(&q, &P, sizeof(P)));
  OK(parse(j.c_str()) && xhPlanJson(P) == j);
  OK(parse(R"({"on":false})") && P.n == 2 && !P.on);
  OK(parse(R"({"slots":[]})") && P.n == 0 && !P.on);
  // Ungültiges ändert nichts
  P.on = 1;
  const XhPlan before = P;
  for (const char *b : {"{}", "[]", R"({"on":1})", R"({"slots":{}})", R"({"slots":[1]})", R"({"slots":[{}]})",
       R"({"slots":[{"d":0,"t":"06:45","c":1,"a":"on"}]})", R"({"slots":[{"d":128,"t":"06:45","c":1,"a":"on"}]})",
       R"({"slots":[{"d":1,"t":"24:00","c":1,"a":"on"}]})", R"({"slots":[{"d":1,"t":"06:60","c":1,"a":"on"}]})",
       R"({"slots":[{"d":1,"t":"6:45","c":1,"a":"on"}]})", R"({"slots":[{"d":1,"t":"0x:45","c":1,"a":"on"}]})",
       R"({"slots":[{"d":1,"t":"06:45","c":3,"a":"on"}]})", R"({"slots":[{"d":1,"t":"06:45","c":0,"a":"on"}]})",
       R"({"slots":[{"d":1,"t":"06:45","c":1,"a":"x"}]})", R"({"slots":[{"d":1,"t":"06:45","c":1,"a":"pos"}]})",
       R"({"slots":[{"d":1,"t":"06:45","c":1,"a":"pos","v":101}]})", R"({"slots":[{"d":257,"t":"06:45","c":1,"a":"on"}]})"}) {
    OK(!parse(b)); OK(!memcmp(&before, &P, sizeof(P)));
  }
  String many = "{\"slots\":[";
  for (int i = 0; i < 17; i++) { many += i ? "," : ""; many += R"({"on":false,"d":127,"t":"23:59","c":1,"a":"pos","v":100})"; if (i == 15) OK(parse((many + "]}").c_str())); }
  printf("größter Plan: %zu Byte\n", xhPlanJson(P).size());
  OK(!parse((many + "]}").c_str()) && P.n == 16);
  // Wochentage und Ortsminute über viele Jahre gegen localtime
  for (time_t t = 1700000000; t < 2500000000; t += 86400 * 3 + 3607) {
    struct tm l = *localtime(&t); const int32_t m = xhLocalMinute(t);
    OK(xhWeekday(m) == (l.tm_wday + 6) % 7 && m % 1440 == l.tm_hour * 60 + l.tm_min);
  }
  // Eine Woche: Mo-Fr 06:45, genau einmal je Tag, zur richtigen Minute, bei jeder Abfragerate
  parse(R"({"on":true,"slots":[{"d":31,"t":"06:45","c":1,"a":"open"}]})");
  for (int step : {1, 7, 59, 61, 150, 600}) {
    XhPlanClock c; std::vector<time_t> w;
    OK(run(c, at(2026, 12, 28, 0, 0), at(2027, 1, 3, 23, 59), step, &w) == 5);
    for (time_t t : w) { const int32_t m = xhLocalMinute(t); OK(m % 1440 >= 405 && m % 1440 < 405 + step / 60 + 1 && xhWeekday(m) < 5); }
  }
  { XhPlanClock c; OK(run(c, at(2026, 12, 28, 6, 45, 1), at(2026, 12, 28, 7, 0), 1) == 0); }   // Neustart in der Minute
  { XhPlanClock c; OK(run(c, at(2026, 12, 28, 6, 44, 59), at(2026, 12, 28, 7, 0), 1) == 1); }
  { XhPlanClock c; c.tick(P, at(2026, 12, 28, 6, 44), [](const XhSlot &) { OK(false); });      // Uhr springt etwas vor und zurück
    int n = 0; auto f = [&](const XhSlot &) { n++; };
    c.tick(P, at(2026, 12, 28, 6, 45), f); c.tick(P, at(2026, 12, 28, 6, 44, 58), f); c.tick(P, at(2026, 12, 28, 6, 45, 2), f); OK(n == 1); }
  { XhPlanClock c; c.tick(P, at(2026, 12, 28, 3, 0), [](const XhSlot &) {}); c.tick(P, at(2026, 12, 28, 12, 0), [](const XhSlot &) { OK(false); }); OK(c.last == xhLocalMinute(at(2026, 12, 28, 12, 0))); }
  { XhPlanClock c; c.tick(P, 100, [](const XhSlot &) { OK(false); }); OK(c.last == 0); }
  // Aktion „send“ der IR Bridge, Kanäle bis 99
  OK(parse(R"({"slots":[{"d":1,"t":"18:00","c":99,"a":"send"}]})", 99) && P.slot[0].act == XP_SEND);
  OK(strstr(xhPlanJson(P).c_str(), "\"c\":99,\"a\":\"send\"}"));
  OK(!parse(R"({"slots":[{"d":1,"t":"18:00","c":100,"a":"send"}]})", 99));
  // Zeitumstellung: 02:30 am 28.3.2027 fehlt, am 31.10.2027 gibt es sie zweimal. Beides genau einmal schalten
  parse(R"({"on":true,"slots":[{"d":127,"t":"02:30","c":1,"a":"on"},{"d":127,"t":"03:00","c":1,"a":"off"},{"d":127,"t":"01:59","c":1,"a":"on"}]})");
  { XhPlanClock c; std::vector<time_t> w; OK(run(c, at(2027, 3, 28, 0, 0), at(2027, 3, 28, 6, 0), 5, &w) == 3); OK(localtime(&w[1])->tm_hour == 3); }
  { XhPlanClock c; OK(run(c, at(2027, 10, 31, 0, 0), at(2027, 10, 31, 6, 0), 5) == 3); }
  // Pausiert: ganz oder einzeln
  P.on = 0; { XhPlanClock c; OK(run(c, at(2027, 5, 1, 0, 0), at(2027, 5, 2, 0, 0), 30) == 0); }
  P.on = 1; P.slot[0].val |= 0x80; { XhPlanClock c; OK(run(c, at(2027, 5, 1, 0, 0), at(2027, 5, 2, 0, 0), 30) == 2); }
  // Nächste Schaltung, 28.12.2026 ist ein Montag
  auto fits = [](const XhSlot &s) { return s.ch == 1; };
  auto what = [](const XhSlot &s) { return String(XP_KEY[s.act]); };
  parse(R"({"on":true,"slots":[{"d":1,"t":"06:45","c":1,"a":"open"},{"d":127,"t":"05:00","c":2,"a":"on"}]})");
  OK(xhPlanNextText(P, at(2026, 12, 28, 6, 44), fits, what) == "heute 06:45 open");
  OK(xhPlanNextText(P, at(2026, 12, 28, 6, 45), fits, what) == "Mo 06:45 open");
  OK(xhPlanNextText(P, at(2026, 12, 27, 23, 59), fits, what) == "morgen 06:45 open");
  OK(xhPlanNextText(P, at(2026, 12, 25, 12, 0), fits, what) == "Mo 06:45 open");
  OK(xhPlanNextText(P, 5, fits, what) == "Uhrzeit unbekannt");
  P.on = 0; OK(xhPlanNextText(P, at(2026, 12, 25, 12, 0), fits, what) == "pausiert");
  P.on = 1; P.n = 0; OK(xhPlanNextText(P, at(2026, 12, 25, 12, 0), fits, what) == "keine");
  printf("%d Prüfungen, 0 Fehler\n", checks);
}
