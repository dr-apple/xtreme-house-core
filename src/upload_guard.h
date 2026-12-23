// Ablauf eines Firmware-Uploads, ohne Arduino-Abhängigkeit, damit er am Rechner testbar ist.
//
// Bricht ein Upload ab, bleibt die Update-Bibliothek offen. begin() liefert beim nächsten Versuch dann nur false, ohne
// einen Fehler zu setzen, write() hängt die neuen Daten an die alten an und end(true) meldet Erfolg. Das Gerät startet
// danach nicht mehr. Deshalb: offene Uploads verwerfen, und nur eine Anfrage darf gleichzeitig schreiben.
#pragma once
#include <stddef.h>
#include <stdint.h>

template <typename Updater>
struct XhUpload {
  static const uint32_t STALL_MS = 15000;  // so lange ohne Daten gilt ein Upload als abgerissen
  enum Result : uint8_t { OK, BUSY, FAILED };

  Updater &upd;
  const void *owner = nullptr;
  uint32_t lastAt = 0;
  bool done = false;

  explicit XhUpload(Updater &u) : upd(u) {}

  void drop() {
    if (upd.isRunning()) upd.end(false);
  }

  // Beginn eines Uploads. false = abgelehnt, weil gerade ein anderer läuft
  bool start(const void *who, uint32_t now, size_t space) {
    if (owner && owner != who && now - lastAt < STALL_MS) return false;
    drop();
    owner = who;
    lastAt = now;
    done = false;
    upd.runAsync(true);  // ohne yield() aus dem Upload-Callback (sonst Panic im Systemkontext)
    if (!upd.begin(space)) drop();
    return true;
  }

  void data(const void *who, uint32_t now, uint8_t *buf, size_t len, bool final) {
    if (owner != who) return;
    lastAt = now;
    if (!upd.isRunning()) return;
    if (upd.hasError() || upd.write(buf, len) != len) {
      drop();
      return;
    }
    if (!final) return;
    done = upd.end(true) && !upd.hasError();
    if (!done) drop();  // bei falscher Prüfsumme bleibt die Bibliothek sonst offen
  }

  // Verbindung weg: angefangenen Upload verwerfen
  void gone(const void *who) {
    if (owner != who) return;
    owner = nullptr;
    drop();
  }

  // Anfrage vollständig: Ergebnis abholen
  Result finish(const void *who) {
    if (owner != who) return BUSY;
    owner = nullptr;
    if (done) return OK;
    drop();
    return FAILED;
  }
};
