// Fünfmal kurz Strom aus und ein: das Gerät vergisst sein WLAN und öffnet das Setup-Netz (nur ESP8266).
// Eigener Flash-Sektor, jeder Start hängt ein Wort an. So kann das ständige Ausschalten keine Einstellungen beschädigen.
#pragma once
#if __has_include(<Arduino.h>)
#include <Arduino.h>
#include <flash_hal.h>  // FS_PHYS_ADDR
#endif

static const uint8_t XH_RESET_STARTS = 5;
static const uint32_t XH_RESET_RUN_MS = 10000;  // so lange gelaufen: der Start zählt nicht mehr
static const uint32_t XH_RESET_SECTOR = 4096, XH_RESET_MARK = 0x424F4F54, XH_RESET_OK = 0;
static uint32_t xhResetAddr = 0, xhResetSlot = 0;

// Einmal in setup(). addr: Anfang eines Sektors, den sonst nichts benutzt. true: WLAN-Daten jetzt löschen
static bool xhPowerReset(uint32_t addr) {
  xhResetAddr = 0;
  // Ist der Chip kleiner als angenommen, läge der Sektor mitten in der Firmware: dann gar nichts tun
  if (addr % XH_RESET_SECTOR || addr + XH_RESET_SECTOR > ESP.getFlashChipRealSize()) return false;
  const uint32_t slots = XH_RESET_SECTOR / 4;
  uint32_t buf[32], n = 0;
  bool end = false;
  xhResetSlot = 0;
  while (!end && xhResetSlot < slots) {
    if (!ESP.flashRead(addr + xhResetSlot * 4, buf, sizeof(buf))) return false;
    for (uint8_t i = 0; i < 32; i++) {
      if (buf[i] == 0xFFFFFFFF) {
        end = true;
        break;
      }
      n = buf[i] == XH_RESET_MARK ? n + 1 : 0;
      xhResetSlot++;
    }
  }
  xhResetAddr = addr;
  const uint32_t reason = ESP.getResetInfoPtr()->reason;
  if (reason != REASON_DEFAULT_RST && reason != REASON_EXT_SYS_RST) return false;  // Neustart, Update, Absturz
  if (n >= XH_RESET_STARTS) n = 0;  // Fremde Daten im Sektor
  uint32_t mark = XH_RESET_MARK;
  if (xhResetSlot >= slots) {
    if (!ESP.flashEraseSector(addr / XH_RESET_SECTOR)) {
      xhResetAddr = 0;
      return false;
    }
    xhResetSlot = 0;
    for (uint32_t i = 0; i < n; i++) ESP.flashWrite(addr + xhResetSlot++ * 4, &mark, 4);  // bisherige Zählung mitnehmen
  }
  if (!ESP.flashWrite(addr + xhResetSlot * 4, &mark, 4)) return false;
  return n + 1 >= XH_RESET_STARTS;
}

// Nach dem Löschen der WLAN-Daten aufrufen, sonst übernimmt das xhPowerResetLoop() nach 10 Sekunden
static void xhPowerResetDone() {
  uint32_t ok = XH_RESET_OK;
  if (xhResetAddr && xhResetSlot < XH_RESET_SECTOR / 4) ESP.flashWrite(xhResetAddr + xhResetSlot * 4, &ok, 4);
  xhResetAddr = 0;
}

// In loop()
static void xhPowerResetLoop() {
  if (xhResetAddr && millis() >= XH_RESET_RUN_MS) xhPowerResetDone();
}
