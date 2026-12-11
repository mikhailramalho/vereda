// RUN: --unwind 64
// RUN: -m32 --unwind 64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char *e;
  { const char *s = "";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 0);
    __VERIFIER_assert(vstrtod == (double)(0.));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 0);
    __VERIFIER_assert(vstrtof == (float)(0.f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 0);
    __VERIFIER_assert(vstrtold == (long double)(0.L));
  }
  { const char *s = " \t+.";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 0);
    __VERIFIER_assert(vstrtod == (double)(0.));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 0);
    __VERIFIER_assert(vstrtof == (float)(0.f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 0);
    __VERIFIER_assert(vstrtold == (long double)(0.L));
  }
  { const char *s = "xyz";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 0);
    __VERIFIER_assert(vstrtod == (double)(0.));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 0);
    __VERIFIER_assert(vstrtof == (float)(0.f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 0);
    __VERIFIER_assert(vstrtold == (long double)(0.L));
  }
}
