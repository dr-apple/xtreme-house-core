#!/bin/sh
# Aufruf: test/upload.sh <firmware.bin>   (macOS, braucht PlatformIO mit espressif8266)
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
C=${ARDUINO_CORE:-$HOME/.platformio/packages/framework-arduinoespressif8266/cores/esp8266}
mkdir "$T/core"; cp "$C/Updater.h" "$C/Updater.cpp" "$T/core/"
gzip -9 -c "$1" > "$T/fw.gz"
c++ -std=c++17 -w -fsanitize=address,undefined -Itest/stubs -I"$T/core" test/test_upload.cpp "$T/core/Updater.cpp" -o "$T/t"
"$T/t" "$1" "$T/fw.gz"
