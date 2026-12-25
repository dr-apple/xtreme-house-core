// ESP32-Teil von secure_io.h: gleiche Verfahren und gleiches Dateiformat wie beim ESP8266, gerechnet über PSA.
#pragma once
#include <esp_random.h>
#include <psa/crypto.h>

// SHA-256 über zwei Stücke
static bool xhSha256(const uint8_t *a, size_t an, const uint8_t *b, size_t bn, uint8_t *out) {
  psa_crypto_init();
  psa_hash_operation_t op = PSA_HASH_OPERATION_INIT;
  size_t n = 0;
  const bool ok = psa_hash_setup(&op, PSA_ALG_SHA_256) == PSA_SUCCESS && psa_hash_update(&op, a, an) == PSA_SUCCESS &&
                  psa_hash_update(&op, b, bn) == PSA_SUCCESS && psa_hash_finish(&op, out, 32, &n) == PSA_SUCCESS;
  if (!ok) {
    psa_hash_abort(&op);
    esp_fill_random(out, 32);  // nie einen vorhersagbaren Wert liefern
  }
  return ok;
}

// HMAC-SHA256 nach RFC 2104
struct XhHmac {
  psa_hash_operation_t inner = PSA_HASH_OPERATION_INIT, outer = PSA_HASH_OPERATION_INIT;
  bool ok = false;
  XhHmac(const uint8_t *key, size_t n) {
    uint8_t k[64] = {0}, pad[64];
    psa_crypto_init();
    if (n > 64) xhSha256(key, n, nullptr, 0, k);
    else memcpy(k, key, n);
    for (int i = 0; i < 64; i++) pad[i] = k[i] ^ 0x36;
    ok = psa_hash_setup(&inner, PSA_ALG_SHA_256) == PSA_SUCCESS && psa_hash_update(&inner, pad, 64) == PSA_SUCCESS;
    for (int i = 0; i < 64; i++) pad[i] = k[i] ^ 0x5c;
    ok = ok && psa_hash_setup(&outer, PSA_ALG_SHA_256) == PSA_SUCCESS && psa_hash_update(&outer, pad, 64) == PSA_SUCCESS;
  }
  ~XhHmac() {
    psa_hash_abort(&inner);
    psa_hash_abort(&outer);
  }
  // Der vorbereitete Schlüssel bleibt erhalten, so sind viele Runden schnell
  bool run(const uint8_t *a, size_t an, const uint8_t *b, size_t bn, uint8_t *out) {
    psa_hash_operation_t i = PSA_HASH_OPERATION_INIT, o = PSA_HASH_OPERATION_INIT;
    uint8_t h[32];
    size_t n = 0;
    const bool good = ok && psa_hash_clone(&inner, &i) == PSA_SUCCESS && psa_hash_update(&i, a, an) == PSA_SUCCESS &&
                      psa_hash_update(&i, b, bn) == PSA_SUCCESS && psa_hash_finish(&i, h, 32, &n) == PSA_SUCCESS &&
                      psa_hash_clone(&outer, &o) == PSA_SUCCESS && psa_hash_update(&o, h, 32) == PSA_SUCCESS &&
                      psa_hash_finish(&o, out, 32, &n) == PSA_SUCCESS;
    if (!good) {
      psa_hash_abort(&i);
      psa_hash_abort(&o);
    }
    return good;
  }
};

static bool pbkdf2(const uint8_t *pass, size_t plen, const uint8_t *salt, size_t slen, uint32_t iter, uint8_t *out, size_t outlen) {
  XhHmac mac(pass, plen);
  size_t done = 0;
  for (uint32_t block = 1; done < outlen; block++) {
    uint8_t u[32], t[32];
    const uint8_t be[4] = {(uint8_t)(block >> 24), (uint8_t)(block >> 16), (uint8_t)(block >> 8), (uint8_t)block};
    if (!mac.run(salt, slen, be, 4, u)) return false;
    memcpy(t, u, 32);
    for (uint32_t j = 1; j < iter; j++) {
      if (!mac.run(u, 32, nullptr, 0, u)) return false;
      for (int k = 0; k < 32; k++) t[k] ^= u[k];
    }
    const size_t take = (outlen - done) < 32 ? (outlen - done) : 32;
    memcpy(out + done, t, take);
    done += take;
  }
  return true;
}

// AES-256-CTR, Zähler beginnt bei 1. Ver- und Entschlüsseln sind derselbe Schritt. in und out dürfen gleich sein
static bool xhAesCtr(const uint8_t *key, const uint8_t *nonce, const uint8_t *in, size_t n, uint8_t *out) {
  psa_crypto_init();
  psa_key_attributes_t at = PSA_KEY_ATTRIBUTES_INIT;
  psa_set_key_usage_flags(&at, PSA_KEY_USAGE_ENCRYPT);
  psa_set_key_algorithm(&at, PSA_ALG_CTR);
  psa_set_key_type(&at, PSA_KEY_TYPE_AES);
  psa_set_key_bits(&at, 256);
  psa_key_id_t id = 0;
  if (psa_import_key(&at, key, 32, &id) != PSA_SUCCESS) return false;
  uint8_t iv[16] = {0};
  memcpy(iv, nonce, 12);
  iv[15] = 1;
  psa_cipher_operation_t op = PSA_CIPHER_OPERATION_INIT;
  size_t len = 0, rest = 0;
  const bool ok = psa_cipher_encrypt_setup(&op, id, PSA_ALG_CTR) == PSA_SUCCESS && psa_cipher_set_iv(&op, iv, 16) == PSA_SUCCESS &&
                  psa_cipher_update(&op, in, n, out, n, &len) == PSA_SUCCESS &&
                  psa_cipher_finish(&op, out + len, n - len, &rest) == PSA_SUCCESS && len + rest == n;
  if (!ok) psa_cipher_abort(&op);
  psa_destroy_key(id);
  return ok;
}

static bool sealConfig(const String &pass, const uint8_t *plain, size_t n, String &saltB64, String &ivB64, String &dataB64, String &macB64) {
  uint8_t salt[16], nonce[12], keys[64], mac[32];
  esp_fill_random(salt, sizeof(salt));
  esp_fill_random(nonce, sizeof(nonce));
  uint8_t *ct = (uint8_t *)malloc(n);
  if (!ct) return false;
  const bool ok = pbkdf2((const uint8_t *)pass.c_str(), pass.length(), salt, sizeof(salt), KDF_ITER, keys, sizeof(keys)) &&
                  xhAesCtr(keys, nonce, plain, n, ct) && XhHmac(keys + 32, 32).run(nonce, sizeof(nonce), ct, n, mac);
  if (ok) {
    saltB64 = b64enc(salt, sizeof(salt));
    ivB64 = b64enc(nonce, sizeof(nonce));
    dataB64 = b64enc(ct, n);
    macB64 = b64enc(mac, sizeof(mac));
  }
  free(ct);
  return ok;
}

static bool openConfig(const String &pass, const String &saltB64, const String &ivB64, const String &dataB64, const String &macB64,
                       uint8_t *out, size_t cap, size_t &outLen) {
  uint8_t salt[32], nonce[16], mac[40], keys[64], calc[32];
  const int sl = b64dec(saltB64, salt, sizeof(salt));
  const int il = b64dec(ivB64, nonce, sizeof(nonce));
  const int ml = b64dec(macB64, mac, sizeof(mac));
  if (sl <= 0 || il != 12 || ml != 32) return false;
  const int dl = b64dec(dataB64, out, cap);
  if (dl < 0) return false;
  if (!pbkdf2((const uint8_t *)pass.c_str(), pass.length(), salt, sl, KDF_ITER, keys, sizeof(keys))) return false;
  if (!XhHmac(keys + 32, 32).run(nonce, 12, out, dl, calc)) return false;
  uint8_t diff = 0;
  for (int k = 0; k < 32; k++) diff |= calc[k] ^ mac[k];
  if (diff != 0 || !xhAesCtr(keys, nonce, out, dl, out)) return false;
  outLen = dl;
  return true;
}
