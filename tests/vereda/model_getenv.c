// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// getenv gives null or a NUL-terminated string of the C library's, not a
// heap object of the program's, and changes nothing else (#773).
#include <stdlib.h>
#include <string.h>
extern void __VERIFIER_assert(int);
int main(void) {
  int keep[2] = {1, 2};
  char *v = getenv("HOME");
  if (v) {
    size_t n = strlen(v);
    __VERIFIER_assert(v[n] == 0);
  }
  char *w = getenv("PATH");
  if (w && w[0])
    __VERIFIER_assert(strlen(w) > 0);
  __VERIFIER_assert(keep[0] == 1 && keep[1] == 2);
  return 0;
}
