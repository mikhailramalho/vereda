// RUN: --unwind 64
// RUN: -m32 --unwind 64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char *e;
  { const char *s = "1234567890123456789012345!";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 25);
    __VERIFIER_assert(vstrtod >= 0);
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 25);
    __VERIFIER_assert(vstrtof >= 0);
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 25);
    __VERIFIER_assert(vstrtold >= 0);
  }
  { const char *s = "-1e99999x";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 8);
    __VERIFIER_assert(vstrtod <= 0);
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 8);
    __VERIFIER_assert(vstrtof <= 0);
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 8);
    __VERIFIER_assert(vstrtold <= 0);
  }
}
