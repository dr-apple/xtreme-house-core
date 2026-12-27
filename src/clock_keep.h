// Uhrzeit über einen Neustart retten (ESP8266): Der RTC-Speicher bleibt bei Neustart, Update und Absturz erhalten, nur
// ein Stromausfall löscht ihn. So läuft die Zeitschaltuhr weiter, auch wenn beim Neustart kein WLAN da ist
//
//   setup(): xhClockRestore(TZ, planClock.last);
//   loop():  xhClockKeep(planClock.last);
#pragma once
#include <Arduino.h>
#include <sys/time.h>
#include <time.h>

#ifndef XH_CLOCK_RTC
#define XH_CLOCK_RTC 100  // Block im RTC-Speicher, 0 bis 31 braucht das Update
#endif

struct XhClockMem {
  uint32_t magic, sec, ms;
  int32_t last;  // zuletzt ausgewertete Minute der Zeitschaltuhr
  uint32_t check;
  uint32_t sum() const { return (magic ^ (sec * 2654435761UL) ^ (ms << 20) ^ ((uint32_t)last * 40503UL)) + 0x5A5A1234; }
};
static const uint32_t XH_CLOCK_MAGIC = 0x58434C4B;

static void xhClockKeep(int32_t last) {
  static uint32_t at = 0;
  if (millis() - at < 100) return;
  at = millis();
  timeval tv;
  gettimeofday(&tv, nullptr);
  if (tv.tv_sec < 1700000000) return;  // Uhrzeit noch nicht bekannt
  XhClockMem m = {XH_CLOCK_MAGIC, (uint32_t)tv.tv_sec, (uint32_t)(tv.tv_usec / 1000), last, 0};
  m.check = m.sum();
  ESP.rtcUserMemoryWrite(XH_CLOCK_RTC, (uint32_t *)&m, sizeof(m));
}

// true, wenn die Uhrzeit wieder da ist. last wird nur nach einem gewollten Neustart übernommen: Dann holt die
// Zeitschaltuhr eine Schaltzeit nach, die genau in den Neustart fiel. Nach einem Absturz soll sich nichts wiederholen
static bool xhClockRestore(const char *tz, int32_t &last) {
  const uint32_t reason = ESP.getResetInfoPtr()->reason;
  if (reason == REASON_DEFAULT_RST || reason == REASON_EXT_SYS_RST) return false;
  XhClockMem m;
  if (!ESP.rtcUserMemoryRead(XH_CLOCK_RTC, (uint32_t *)&m, sizeof(m))) return false;
  if (m.magic != XH_CLOCK_MAGIC || m.check != m.sum() || m.sec < 1700000000 || m.ms > 999) return false;
  setTZ(tz);
  const uint32_t ms = m.ms + 200 + millis();  // Bootloader und Start bis hierher
  timeval tv = {(time_t)(m.sec + ms / 1000), (suseconds_t)(ms % 1000 * 1000)};
  settimeofday(&tv, nullptr);
  if (reason == REASON_SOFT_RESTART) last = m.last;
  return true;
}
