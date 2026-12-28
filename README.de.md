# xtreme-house-core

[English](README.md) · **Deutsch**

Gemeinsame Firmware-Bausteine für xtreme-house-Module (ESP8266 und ESP32). Verwendet von allen xtreme-house-Firmwares. Beim ESP32 kommen Webserver, Update und Verschlüsselung aus `src/esp32/`, die Dateinamen beim Einbinden sind dieselben. Als Webserver dient dort `esp_http_server` von Espressif statt ESPAsyncWebServer.

- `secure_io.h`: verschlüsselter Export/Import der Konfiguration (PBKDF2-HMAC-SHA256, AES-256-CTR, HMAC-SHA256)
- `trust_anchors.h`: TLS-Trust-Anker für GitHub
- `github_update.h`: Versionsprüfung gegen GitHub-Releases, benötigt vor dem Include `#define UPD_REPO "owner/repo"`. `updAbort()` bricht eine laufende Prüfung ab, sie wird beim nächsten `updateTick()` nachgeholt. Auf dem ESP8266 beginnt die Prüfung erst, wenn keine Web-Verbindung offen ist und der Speicher reicht, und der Webserver nimmt währenddessen nur wenige Verbindungen an (ab 0.3.3). `#define UPD_TLS_STACK 7200` vor dem Include legt einen größeren Stapel für die Verschlüsselung an, nötig mit Hardware-Timer
- `clock_keep.h`: rettet die Uhrzeit über Neustart, Update und Absturz (ESP8266, ab 0.3.5). Die Zeitschaltuhr läuft damit auch ohne WLAN weiter, nur ein Stromausfall löscht die Zeit
- `wifi_rescue.h`: `xhWifiRescue(known, idle)` meldet, wenn das Gerät 10 Minuten nicht ins WLAN zurückfindet und ein Neustart nötig ist (ESP8266, ab 0.3.4). Ist jemand mit dem Setup-Netz verbunden, wartet es
- `host_name.h`: Name im Netzwerk aus dem Gerätenamen (ab 0.3.7), aus „Küche Licht“ wird `kueche-licht.local`. Ohne Gerätenamen gilt die Kennung des Moduls. Ist der Name schon vergeben, wird das Ende der Kennung angehängt (ESP32: `-2`). Ein neuer Gerätename gilt ohne Neustart. Test: `test/test_host_name.cpp`
- `wifi_scan.h`: WLAN-Suche für die Netzwerk-Einstellungen, die Liste zeigt `wlanSuche()` aus `web_ui.h`
- `power_reset.h`: fünfmal kurz Strom aus und ein löscht das WLAN (nur ESP8266, braucht einen freien Flash-Sektor). Test: `test/test_power_reset.cpp`
- `web_update.h`: Route `POST /api/update` für den Firmware-Upload, nach `github_update.h` einbinden. Abgebrochene Uploads werden verworfen, nur einer läuft gleichzeitig, optional prüft `?md5=` die Datei. Test: `test/upload.sh <firmware.bin>`
- `web_ui.h`: gemeinsame Weboberfläche (Design, Kopfzeile, Reiter, Sprache, Sicherung, Firmware, Neustart); jedes Gerät liefert nur seine Ansichten. Die Kopfzeile zeigt den Produktnamen und darunter den Gerätenamen, im Tab des Browsers steht der Gerätename vorn (ab 0.3.7)
- `device_button.h`: Neustart-Knopf für Home Assistant (MQTT-Discovery), meldet auf Wunsch die Firmware-Version
- `multipart.h`: holt die Datei aus einem Upload (nur ESP32). Test: `test/test_multipart.cpp`
- `week_plan.h`: Zeitschaltuhr mit 16 Schaltzeiten je Wochentag, prüft und speichert den Plan als JSON, kennt Sommer- und Winterzeit. Den Reiter dazu liefert `web_ui.h` (Ansicht `plan`, braucht `/api/plan`). Test: `test/test_week_plan.cpp`
- `web_auth.h`: optionaler Passwortschutz der Weboberfläche (HTTP Basic, nur Hash gespeichert)

Einbindung in PlatformIO:

```ini
lib_deps =
    https://github.com/dr-apple/xtreme-house-core.git#v0.3.0
```
