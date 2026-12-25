// c++ -std=c++17 -fsanitize=address,undefined test/test_multipart.cpp -o /tmp/t && /tmp/t
#include <cstdio>
#include <random>
#include <string>
#include <vector>
#include "../src/multipart.h"

static int runs = 0, bad = 0;
static void check(bool ok, const char *what) { runs++; if (!ok) { bad++; printf("FEHLER: %s\n", what); } }
static std::mt19937 rnd(1);

static XhMultipart::State run(const std::string &msg, const std::string &type, size_t cap, size_t maxStep, std::string &out) {
  std::vector<uint8_t> buf(cap);
  XhMultipart p;
  out.clear();
  if (!p.begin(type.c_str())) return XhMultipart::BAD;
  for (size_t at = 0; at < msg.size();) {
    size_t n = std::min({cap - p.fill, msg.size() - at, 1 + rnd() % maxStep});
    if (!n) { check(false, "kein Platz im Puffer"); break; }
    memcpy(buf.data() + p.fill, msg.data() + at, n);
    at += n;
    p.feed(buf.data(), cap, n, [&](uint8_t *d, size_t len) { out.append((char *)d, len); });
  }
  return p.state;
}

int main() {
  const std::string bounds[] = {"x", "----WebKitFormBoundaryAbC123", "------------------------d74496d66958873e", std::string(70, '-')};
  for (const std::string &b : bounds)
    for (int i = 0; i < 400; i++) {
      std::string file(i < 5 ? i : rnd() % 9000, 0);
      for (char &c : file) c = "\r\n-xa"[rnd() % 5];  // möglichst viele falsche Anfänge
      const std::string mark = "\r\n--" + b;
      for (size_t at; (at = file.find(mark)) != std::string::npos;) file[at] = 'a';
      if (i % 3 == 0) file += mark.substr(0, mark.size() - 1);  // endet fast wie das Trennzeichen
      if ((file + mark).find(mark) != file.size()) continue;
      const std::string head = "--" + b + "\r\nContent-Disposition: form-data; name=\"firmware\"; filename=\"f.bin\"\r\nContent-Type: application/octet-stream\r\n\r\n";
      const std::string msg = head + file + mark + "--\r\n";
      std::string out;
      const std::string type = "multipart/form-data; boundary=" + (i & 1 ? "\"" + b + "\"" : b);
      check(run(msg, type, 2048, i % 4 ? 2048 : 3, out) == XhMultipart::DONE && out == file, "Inhalt");
      check(run(msg.substr(0, head.size() + file.size()), type, 2048, 2048, out) != XhMultipart::DONE, "abgeschnitten");
    }
  std::string out;
  check(run("--y\r\n\r\nabc\r\n--y--", "multipart/form-data; boundary=x", 512, 99, out) == XhMultipart::BAD, "falsches Trennzeichen");
  check(run("--x\r\n" + std::string(3000, 'k'), "multipart/form-data; boundary=x", 512, 99, out) == XhMultipart::BAD, "Kopf zu lang");
  check(run("abc", "application/json", 512, 99, out) == XhMultipart::BAD, "kein Multipart");
  check(run("abc", "multipart/form-data; boundary=" + std::string(71, 'a'), 512, 99, out) == XhMultipart::BAD, "Trennzeichen zu lang");
  printf("%d Prüfungen, %d Fehler\n", runs, bad);
  return bad != 0;
}
