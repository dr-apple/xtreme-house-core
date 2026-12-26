// c++ -std=c++17 test/test_power_reset.cpp && ./a.out
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <cstdlib>
enum { REASON_DEFAULT_RST = 0, REASON_WDT_RST = 1, REASON_EXCEPTION_RST = 2, REASON_SOFT_RESTART = 4, REASON_EXT_SYS_RST = 6 };
struct Info { uint32_t reason; };
static uint32_t gMs = 0;
static uint32_t millis() { return gMs; }
struct FakeEsp {
  std::vector<uint8_t> f = std::vector<uint8_t>(0x400000, 0xFF);
  uint32_t real = 0x400000, erases = 0, outside = 0, lo = 0x302000, hi = 0x303000;
  bool failRead = false, failWrite = false, failErase = false;
  Info info{0};
  uint32_t getFlashChipRealSize() { return real; }
  Info *getResetInfoPtr() { return &info; }
  bool flashRead(uint32_t a, uint32_t *d, size_t n) { if (failRead) return false; if (a < lo || a + n > hi) outside++; memcpy(d, &f[a], n); return true; }
  bool flashWrite(uint32_t a, uint32_t *d, size_t n) {
    if (failWrite) return false;
    if (a < lo || a + n > hi) outside++;
    for (size_t i = 0; i < n; i++) f[a + i] &= ((uint8_t *)d)[i];  // NOR: Schreiben löscht nur Bits
    return true;
  }
  bool flashEraseSector(uint32_t s) { if (failErase) return false; erases++; if (s * 4096 != lo) outside++; memset(&f[s * 4096], 0xFF, 4096); return true; }
} ESP;
#include "../src/power_reset.h"
static int checks = 0, bad = 0;
#define CHECK(x) do { checks++; if (!(x)) { bad++; printf("FEHLER Zeile %d: %s\n", __LINE__, #x); } } while (0)
static const uint32_t A = 0x302000;
static bool start(uint32_t reason, uint32_t runMs) {
  ESP.info.reason = reason;
  gMs = 300;
  const bool r = xhPowerReset(A);
  if (r) xhPowerResetDone();
  for (gMs = 300; gMs <= runMs; gMs += 100) xhPowerResetLoop();
  return r;
}
static void fresh() { ESP = FakeEsp(); }
int main() {
  for (uint32_t why : {REASON_DEFAULT_RST, REASON_EXT_SYS_RST}) {
    fresh();
    for (int i = 0; i < 4; i++) CHECK(!start(why, 2000));
    CHECK(start(why, 2000));
    for (int i = 0; i < 4; i++) CHECK(!start(why, 2000));  // danach beginnt es von vorn
    CHECK(start(why, 2000));
  }
  fresh();  // ein langer Lauf setzt zurück
  for (int i = 0; i < 4; i++) CHECK(!start(0, 2000));
  CHECK(!start(REASON_SOFT_RESTART, 2000));
  fresh();
  for (int i = 0; i < 4; i++) CHECK(!start(0, 2000));
  fresh();
  for (int i = 0; i < 3; i++) start(0, 2000);
  CHECK(!start(0, 11000));
  for (int i = 0; i < 4; i++) CHECK(!start(0, 2000));
  CHECK(start(0, 2000));
  fresh();  // Neustart, Update und Absturz zählen nie
  for (int i = 0; i < 50; i++) for (uint32_t r : {REASON_WDT_RST, REASON_EXCEPTION_RST, REASON_SOFT_RESTART}) CHECK(!start(r, 2000));
  fresh();  // normaler Betrieb über viele Starts, Sektor läuft voll
  for (int i = 0; i < 5000; i++) CHECK(!start(i % 3 ? 0 : REASON_SOFT_RESTART, 12000));
  CHECK(ESP.erases >= 3 && ESP.erases <= 5 && !ESP.outside);
  for (int fill = 1015; fill <= 1024; fill++) {  // Zählung über den Sektorwechsel hinweg
    fresh();
    for (int i = 0; i < fill; i++) start(0, 12000);
    for (int i = 0; i < 4; i++) CHECK(!start(0, 2000));
    CHECK(start(0, 2000));
    CHECK(!ESP.outside);
  }
  for (int seed = 0; seed < 300; seed++) {  // fremde Daten im Sektor
    fresh();
    srand(seed);
    for (uint32_t i = 0; i < 4096; i++) ESP.f[A + i] = seed == 0 ? 0 : rand();
    for (int i = 0; i < 4; i++) CHECK(!start(0, 2000));
    CHECK(start(0, 2000));
  }
  fresh();
  for (uint32_t i = 0; i < 1024; i++) { uint32_t m = XH_RESET_MARK; memcpy(&ESP.f[A + i * 4], &m, 4); }
  CHECK(!start(0, 2000));
  for (uint32_t size : {0x80000u, 0x100000u, 0x200000u, 0x302000u}) {  // zu kleiner Chip: kein Zugriff
    fresh();
    ESP.real = size;
    for (int i = 0; i < 20; i++) CHECK(!start(0, 2000));
    for (uint8_t b : ESP.f) if (b != 0xFF) { CHECK(false); break; }
    CHECK(!ESP.erases);
  }
  fresh(); ESP.failRead = true; for (int i = 0; i < 20; i++) CHECK(!start(0, 2000));
  fresh(); ESP.failWrite = true; for (int i = 0; i < 20; i++) CHECK(!start(0, 2000));
  fresh(); memset(&ESP.f[A], 0, 4096); ESP.failErase = true; for (int i = 0; i < 20; i++) CHECK(!start(0, 2000));
  printf("%d Prüfungen, %d Fehler\n", checks, bad);
  return bad != 0;
}
