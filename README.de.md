# xtreme-house-core

[English](README.md) · **Deutsch**

Gemeinsame Firmware-Bausteine für xtreme-house-Module (ESP8266 / Wemos D1 mini). Verwendet von den Relais- und Eingangs-Firmwares.

- `secure_io.h`: verschlüsselter Export/Import der Konfiguration (PBKDF2-HMAC-SHA256, AES-256-CTR, HMAC-SHA256)
- `trust_anchors.h`: TLS-Trust-Anker für GitHub
- `github_update.h`: Versionsprüfung gegen GitHub-Releases, benötigt vor dem Include `#define UPD_REPO "owner/repo"`

Einbindung in PlatformIO:

```ini
lib_deps =
    https://github.com/dr-apple/xtreme-house-core.git#v0.1.0
```
