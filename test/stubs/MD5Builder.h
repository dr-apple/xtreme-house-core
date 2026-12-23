#pragma once
#include <Arduino.h>
#define COMMON_DIGEST_FOR_OPENSSL
#include <CommonCrypto/CommonDigest.h>
struct MD5Builder {
  std::vector<uint8_t> d;
  std::string h;
  void begin() { d.clear(); }
  void add(const uint8_t *p, size_t n) { d.insert(d.end(), p, p + n); }
  void calculate() { uint8_t o[16]; CC_MD5(d.data(), d.size(), o); char b[3]; h.clear(); for (uint8_t x : o) { snprintf(b, 3, "%02x", x); h += b; } }
  String toString() const { return String(h); }
  void getBytes(uint8_t *) {}
};
