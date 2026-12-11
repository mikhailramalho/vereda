// RUN: --unwind 64
// RUN: -m32 --unwind 64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char *e;
  { const char *s = "InFiNiTy!";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 8);
    __VERIFIER_assert(vstrtod == (double)(__builtin_inf()));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 8);
    __VERIFIER_assert(vstrtof == (float)(__builtin_inf()));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 8);
    __VERIFIER_assert(vstrtold == (long double)(__builtin_inf()));
  }
  { const char *s = "-iNFx";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 4);
    __VERIFIER_assert(vstrtod == (double)(-__builtin_inf()));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 4);
    __VERIFIER_assert(vstrtof == (float)(-__builtin_inf()));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 4);
    __VERIFIER_assert(vstrtold == (long double)(-__builtin_inf()));
  }
  { const char *s = "infinite";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 3);
    __VERIFIER_assert(vstrtod == (double)(__builtin_inf()));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 3);
    __VERIFIER_assert(vstrtof == (float)(__builtin_inf()));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 3);
    __VERIFIER_assert(vstrtold == (long double)(__builtin_inf()));
  }
}
