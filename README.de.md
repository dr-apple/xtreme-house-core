# xtreme-house-core

[English](README.md) · **Deutsch**

Gemeinsame Firmware-Bausteine für xtreme-house-Module (ESP8266 und ESP32). Verwendet von allen xtreme-house-Firmwares. Beim ESP32 kommen Webserver, Update und Verschlüsselung aus `src/esp32/`, die Dateinamen beim Einbinden sind dieselben. Als Webserver dient dort `esp_http_server` von Espressif statt ESPAsyncWebServer.

- `secure_io.h`: verschlüsselter Export/Import der Konfiguration (PBKDF2-HMAC-SHA256, AES-256-CTR, HMAC-SHA256)
- `trust_anchors.h`: TLS-Trust-Anker für GitHub
- `github_update.h`: Versionsprüfung gegen GitHub-Releases, benötigt vor dem Include `#define UPD_REPO "owner/repo"`. `updAbort()` bricht eine laufende Prüfung ab, sie wird beim nächsten `updateTick()` nachgeholt
- `web_update.h`: Route `POST /api/update` für den Firmware-Upload, nach `github_update.h` einbinden. Abgebrochene Uploads werden verworfen, nur einer läuft gleichzeitig, optional prüft `?md5=` die Datei. Test: `test/upload.sh <firmware.bin>`
- `web_ui.h`: gemeinsame Weboberfläche (Design, Kopfzeile, Reiter, Sprache, Sicherung, Firmware, Neustart); jedes Gerät liefert nur seine Ansichten
- `device_button.h`: Neustart-Knopf für Home Assistant (MQTT-Discovery), meldet auf Wunsch die Firmware-Version
- `multipart.h`: holt die Datei aus einem Upload (nur ESP32). Test: `test/test_multipart.cpp`
- `web_auth.h`: optionaler Passwortschutz der Weboberfläche (HTTP Basic, nur Hash gespeichert)

Einbindung in PlatformIO:

```ini
lib_deps =
    https://github.com/dr-apple/xtreme-house-core.git#v0.2.0
```
