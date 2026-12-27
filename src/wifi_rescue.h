// Rettung für den ESP8266: Nach einem WLAN-Verlust unter hoher Last findet der Chip manchmal nicht mehr ins Netz zurück,
// obwohl die Firmware weiterläuft. Dann hilft nur ein Neustart.
// Aus loop() aufrufen. known: WLAN-Daten sind eingetragen. idle: ein Neustart stört gerade nicht (kein Ausgang an,
// keine Fahrt). Ist jemand mit dem Setup-Netz verbunden, wird nicht neu gestartet
#pragma once
#include <ESP8266WiFi.h>

#ifndef XH_RESCUE_MS
#define XH_RESCUE_MS 600000UL
#endif

static bool xhWifiRescue(bool known, bool idle) {
  static uint32_t lostAt = 0;
  if (!known || WiFi.status() == WL_CONNECTED || WiFi.softAPgetStationNum()) {
    lostAt = 0;
    return false;
  }
  if (!lostAt) lostAt = millis() | 1;
  // mit Vorzeichen: durch das | 1 kann lostAt um 1 ms in der Zukunft liegen
  return idle && (int32_t)(millis() - lostAt) >= (int32_t)XH_RESCUE_MS;
}
