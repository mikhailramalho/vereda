// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^TRUE$
// Both loops read through a pointer that moves one byte per iteration, so
// they stop within the string's object; going past it would be undefined.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);

static unsigned length(const char *s) {
  const char *p = s;
  while (*p)
    p++;
  return p - s;
}

static int compare(const char *a, const char *b) {
  while (*a && *a == *b) {
    a++;
    b++;
  }
  return *a - *b;
}

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1)
    return 0;
  char *s = malloc(n);
  if (!s)
    return 0;
  s[n - 1] = 0;
  return length(s) + compare(s, s + length(s) / 2);
}
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
