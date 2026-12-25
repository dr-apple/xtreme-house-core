// Holt den Inhalt einer Datei aus einer Multipart-Anfrage, in beliebig kleinen Stücken und mit festem Puffer.
// Ohne Arduino-Abhängigkeit, damit es am Rechner testbar ist. Es zählt nur der erste Teil der Anfrage.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct XhMultipart {
  enum State : uint8_t { HEAD, DATA, DONE, BAD };
  static const size_t MARK_MAX = 76;  // "\r\n--" + höchstens 70 Zeichen nach RFC 2046

  State state = BAD;
  size_t fill = 0;  // so viel liegt schon im Puffer

  // Trennzeichen aus dem Kopf "multipart/form-data; boundary=..."
  bool begin(const char *contentType) {
    state = BAD;
    fill = 0;
    const char *b = contentType ? strstr(contentType, "boundary=") : nullptr;
    if (!b) return false;
    b += 9;
    const bool quoted = *b == '"';
    if (quoted) b++;
    const size_t n = strcspn(b, quoted ? "\"" : "; \t\r\n");
    if (!n || n > 70) return false;
    memcpy(mark, "\r\n--", 4);
    memcpy(mark + 4, b, n);
    markLen = n + 4;
    state = HEAD;
    return true;
  }

  // Der Aufrufer hängt neue Daten bei buf + fill an und meldet ihre Länge. Den Dateiinhalt bekommt sink(daten, länge).
  // Was noch zum Trennzeichen gehören könnte, bleibt vorn im Puffer. Er muss größer als MARK_MAX sein
  template <typename Sink>
  void feed(uint8_t *buf, size_t cap, size_t len, Sink sink) {
    fill += len;
    if (state == HEAD) {
      // Die Anfrage beginnt mit dem Trennzeichen ohne den Zeilenumbruch davor
      if (fill >= markLen - 2 && memcmp(buf, mark + 2, markLen - 2)) return fail();
      const size_t at = find(buf, fill, "\r\n\r\n", 4);
      if (at == NONE) {
        if (fill >= cap) fail();  // Kopf länger als der Puffer
        return;
      }
      if (at < markLen - 2) return fail();
      fill -= at + 4;
      memmove(buf, buf + at + 4, fill);
      state = DATA;
    }
    if (state != DATA) {
      fill = 0;
      return;
    }
    const size_t at = find(buf, fill, mark, markLen);
    if (at != NONE) {
      if (at) sink(buf, at);
      state = DONE;
      fill = 0;
      return;
    }
    if (fill < markLen) return;
    const size_t out = fill - (markLen - 1);
    sink(buf, out);
    fill -= out;
    memmove(buf, buf + out, fill);
  }

 private:
  static const size_t NONE = (size_t)-1;
  char mark[MARK_MAX];
  size_t markLen = 0;

  void fail() {
    state = BAD;
    fill = 0;
  }

  static size_t find(const uint8_t *b, size_t n, const char *what, size_t m) {
    for (size_t i = 0; i + m <= n; i++) {
      const uint8_t *p = (const uint8_t *)memchr(b + i, what[0], n - m + 1 - i);
      if (!p) return NONE;
      i = p - b;
      if (!memcmp(p, what, m)) return i;
    }
    return NONE;
  }
};
