// Nachbildung der Arduino-Umgebung, nur so weit, wie Updater.cpp sie braucht
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <functional>
#include <new>
#include <string>
#include <vector>
#define HOST_MOCK 1
#define PROGMEM
#define F(x) x
#define PSTR(x) x
#define FLASH_SECTOR_SIZE 0x1000
#define HIGH 1
#define LOW 0
struct String : std::string { using std::string::string; String() {} String(const std::string &s) : std::string(s) {} String(uint32_t v, int) : std::string(std::to_string(v)) {} };
static const String emptyString;
struct Print { template <class... A> void println(A...) {} template <class... A> void print(A...) {} template <class... A> void printf_P(A...) {} };
struct Stream : Print { int peek() { return -1; } size_t readBytes(uint8_t *, size_t) { return 0; } };
inline void yield() {}
inline void delay(int) {}
inline void digitalWrite(int, int) {}
inline void pinMode(int, int) {}
#define OUTPUT 1
extern uint32_t GPI;
enum FlashMode_t : int { FM_QIO, FM_QOUT, FM_DIO, FM_DOUT };
struct EspClass {
  std::vector<uint8_t> flash = std::vector<uint8_t>(0x400000, 0xFF);
  uint32_t sketch = 600000;
  bool failWrite = false;
  bool checkFlashConfig(bool) { return true; }
  uint32_t getSketchSize() { return sketch; }
  uint32_t getFreeHeap() { return 25000; }
  FlashMode_t getFlashChipMode() { return FM_DOUT; }
  FlashMode_t magicFlashChipMode(uint8_t b) { return (FlashMode_t)b; }
  uint32_t magicFlashChipSize(uint8_t) { return 0x200000; }
  uint32_t getFlashChipSize() { return 0x400000; }
  uint32_t getFlashChipRealSize() { return 0x400000; }
  bool flashEraseSector(uint32_t s) { memset(&flash[s * 4096], 0xFF, 4096); return true; }
  bool flashWrite(uint32_t a, const uint8_t *d, size_t n) { if (failWrite) return false; memcpy(&flash[a], d, n); return true; }
  bool flashRead(uint32_t a, void *d, size_t n) { memcpy(d, &flash[a], n); return true; }
};
extern EspClass ESP;
