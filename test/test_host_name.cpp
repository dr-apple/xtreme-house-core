// c++ -std=c++17 -fsanitize=address,undefined test/test_host_name.cpp && ./a.out
#define XH_HOST_TEST
#include "../src/host_name.h"
#include <cstdio>
#include <cstdlib>
static int checks = 0;
static void is(const char *name, const char *id, const char *want, bool uniq = false) {
  char o[XH_HOST_MAX];
  memset(o, 'X', sizeof(o));
  uniq ? xhHostUnique(name, id, o) : xhHostMake(name, id, o);
  checks++;
  if (strcmp(o, want)) { printf("FEHLER „%s“: %s statt %s\n", name, o, want); exit(1); }
}
int main() {
  is("Backofen", "xhs60_bf1e8c", "backofen");
  is("Küche Licht", "x", "kueche-licht");
  is("ÄÖÜ äöü ß", "x", "aeoeue-aeoeue-ss");
  is("  Bad / EG (links)!  ", "x", "bad-eg-links");
  is("DC-Dimmer", "dc-dimmer", "dc-dimmer");
  is("", "xh25_32ac2e", "xh25-32ac2e");
  is(nullptr, "relais16", "relais16");
  is("---", "xh1l_e443c9", "xh1l-e443c9");
  is("Café № 5", "x", "caf-5");
  is("\xC3", "id", "id");
  is("Größe\xF0\x9F\x98\x80", "id", "groesse");
  is("abcdefghijklmnopqrstuvwxyz0123456789", "id", "abcdefghijklmnopqrstuvwxyz012345");
  is("abcdefghijklmnopqrstuvwxyz01234 6", "id", "abcdefghijklmnopqrstuvwxyz01234");
  is("abcdefghijklmnopqrstuvwxyz01234ü", "id", "abcdefghijklmnopqrstuvwxyz01234");
  is("Rollladen", "xh25_32ac2e", "rollladen-32ac2e", true);
  is("", "xh25_32ac2e", "xh25-32ac2e", true);
  is("abcdefghijklmnopqrstuvwxyz0123456789", "xh25_32ac2e", "abcdefghijklmnopqrstuvwxy-32ac2e", true);
  printf("%d Prüfungen ok\n", checks);
}
