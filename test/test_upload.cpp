// Prüft den Firmware-Upload mit der echten Update-Bibliothek und nachgebildetem Flash:
//   test/upload.sh <firmware.bin> <firmware.bin.gz>
#include <Arduino.h>
#include <Updater.h>
#include "eboot_command.h"
#include "../src/upload_guard.h"
uint32_t GPI = 0, FS_start = 0x40200000 + 0x200000, FS_end = 0x40200000 + 0x3FA000;
EspClass ESP;
eboot_command staged;
bool isStaged = false;
typedef std::vector<uint8_t> Bytes;
static const size_t SPACE = 0x15F000;
static int bad = 0, n = 0;
static void ok(const char *t, bool c) { n++; if (!c) bad++; printf("%s %s\n", c ? "ok  " : "FEHL", t); }
static Bytes load(const char *p) { Bytes b; FILE *f = fopen(p, "rb"); if (!f) { printf("fehlt: %s\n", p); exit(1); } int c; while ((c = fgetc(f)) != EOF) b.push_back(c); fclose(f); return b; }
// Bei unverpackter Firmware trägt die Bibliothek in Byte 2 den Flash-Modus des Chips ein, alles andere muss gleich sein
static bool intact(const Bytes &fw) {
  if (!isStaged || staged.args[2] != fw.size()) return false;
  const uint8_t *f = &ESP.flash[staged.args[0]];
  Bytes soll = fw;
  if (soll[0] == 0xE9) soll[2] = ESP.getFlashChipMode();
  for (size_t i = 0; i < soll.size(); i++) if (f[i] != soll[i]) { printf("     erste Abweichung bei Byte %zu: %02x statt %02x\n", i, f[i], soll[i]); return false; }
  return true;
}
static void fresh() { Update.end(false); Update.clearError(); isStaged = false; ESP.failWrite = false; }
template <class F> static void chunks(const Bytes &fw, size_t from, size_t to, F f) { for (size_t i = from; i < to; i += 1460) { Bytes c(fw.begin() + i, fw.begin() + std::min(i + 1460, to)); f(i, c.data(), c.size(), i + 1460 >= fw.size() && to == fw.size()); } }
static bool alt(const Bytes &fw, size_t to) {  // Ablauf bis Core 0.1.9
  chunks(fw, 0, to, [](size_t i, uint8_t *d, size_t l, bool fin) { if (!i) { Update.runAsync(true); Update.begin(SPACE); } if (!Update.hasError()) Update.write(d, l); if (fin) Update.end(true); });
  return !Update.hasError();
}
typedef XhUpload<UpdaterClass> Up;
static uint32_t t = 1000;
static void neu(Up &u, const void *who, const Bytes &fw, size_t from, size_t to, const char *md5 = nullptr) {
  chunks(fw, from, to, [&](size_t i, uint8_t *d, size_t l, bool fin) { t += 5; if (!i) { if (!u.start(who, t, SPACE)) return; if (md5) Update.setMD5(md5); } u.data(who, t, d, l, fin); });
}
int main(int, char **a) {
  const Bytes bin = load(a[1]), gz = load(a[2]);
  int A, B;
  fresh(); ok("alt: einzelner Upload geht", alt(gz, gz.size()) && intact(gz));
  fresh(); alt(gz, 200000); const bool gemeldet = alt(gz, gz.size());
  ok("alt: Fehler nachgestellt (Erfolg gemeldet, Firmware zerstört)", gemeldet && isStaged && !intact(gz));
  for (const Bytes *fw : {&bin, &gz}) {
    printf("-- %s\n", fw == &bin ? "unverpackt" : "gepackt");
    { fresh(); Up u(Update); neu(u, &A, *fw, 0, fw->size()); ok("einzelner Upload", u.finish(&A) == Up::OK && intact(*fw)); }
    bool all = true;
    for (size_t cut : {(size_t)1460, (size_t)4096, (size_t)5000, (size_t)200000, fw->size() - 1}) { fresh(); Up u(Update); neu(u, &A, *fw, 0, cut); u.gone(&A); all &= !isStaged && !Update.isRunning(); neu(u, &B, *fw, 0, fw->size()); all &= u.finish(&B) == Up::OK && intact(*fw); }
    ok("nach Abbruch an 5 Stellen neu hochladen", all);
    { fresh(); Up u(Update); neu(u, &A, *fw, 0, 200000); neu(u, &B, *fw, 0, 300000); ok("zweiter gleichzeitig: abgelehnt", u.finish(&B) == Up::BUSY); neu(u, &A, *fw, 0, 0); chunks(*fw, 200000, fw->size(), [&](size_t, uint8_t *d, size_t l, bool f) { t += 5; u.data(&A, t, d, l, f); }); ok("der erste bleibt heil", u.finish(&A) == Up::OK && intact(*fw)); }
    { fresh(); Up u(Update); neu(u, &A, *fw, 0, 200000); t += 20000; neu(u, &B, *fw, 0, 100000); uint8_t x[100] = {0}; u.data(&A, t, x, 100, true); u.gone(&A); chunks(*fw, 100740, 100740, [](size_t, uint8_t *, size_t, bool) {}); neu(u, &B, *fw, 0, fw->size()); ok("hängender Upload wird abgelöst, Nachzügler schaden nicht", u.finish(&A) == Up::BUSY && u.finish(&B) == Up::OK && intact(*fw)); }
    { MD5Builder m; m.add(fw->data(), fw->size()); m.calculate(); const std::string h = m.h; fresh(); Up u(Update); neu(u, &A, *fw, 0, fw->size(), h.c_str()); ok("richtige Prüfsumme", u.finish(&A) == Up::OK && intact(*fw)); fresh(); Up v(Update); neu(v, &A, *fw, 0, fw->size(), "00000000000000000000000000000000"); ok("falsche Prüfsumme: nichts installiert", v.finish(&A) == Up::FAILED && !isStaged && !Update.isRunning()); neu(v, &B, *fw, 0, fw->size()); ok("danach wieder möglich", v.finish(&B) == Up::OK && intact(*fw)); }
  }
  printf("-- Sonderfälle\n");
  { fresh(); Up u(Update); ESP.failWrite = true; neu(u, &A, gz, 0, gz.size()); ok("Schreibfehler gemeldet", u.finish(&A) == Up::FAILED && !Update.isRunning()); ESP.failWrite = false; isStaged = false; neu(u, &A, gz, 0, gz.size()); ok("danach wieder möglich", u.finish(&A) == Up::OK && intact(gz)); }
  { fresh(); Up u(Update); Bytes text(9000, 'x'); neu(u, &A, text, 0, text.size()); ok("falsche Datei abgelehnt", u.finish(&A) == Up::FAILED && !isStaged); }
  { fresh(); Up u(Update); ok("Anfrage ohne Datei", u.finish(&A) == Up::BUSY); }
  { fresh(); Up u(Update); u.gone(&A); neu(u, &A, gz, 0, gz.size()); ok("Trennung nach dem Ende stört nicht", u.finish(&A) == Up::OK && (u.gone(&A), intact(gz))); }
  printf("%d Upload-Prüfungen, %d Fehler\n", n, bad);
  return bad > 0;
}
