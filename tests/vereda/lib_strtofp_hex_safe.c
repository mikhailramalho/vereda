// RUN: --unwind 64
// RUN: -m32 --unwind 64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char *e;
  { const char *s = "0x1.8P+1x";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 8);
    __VERIFIER_assert(vstrtod == (double)(3.));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 8);
    __VERIFIER_assert(vstrtof == (float)(3.f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 8);
    __VERIFIER_assert(vstrtold == (long double)(3.L));
  }
  { const char *s = "0X.8p-1";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 7);
    __VERIFIER_assert(vstrtod == (double)(.25));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 7);
    __VERIFIER_assert(vstrtof == (float)(.25f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 7);
    __VERIFIER_assert(vstrtold == (long double)(.25L));
  }
  { const char *s = "-0xA";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 4);
    __VERIFIER_assert(vstrtod == (double)(-10.));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 4);
    __VERIFIER_assert(vstrtof == (float)(-10.f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 4);
    __VERIFIER_assert(vstrtold == (long double)(-10.L));
  }
  { const char *s = "0x.p1";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 1);
    __VERIFIER_assert(vstrtod == (double)(0.));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 1);
    __VERIFIER_assert(vstrtof == (float)(0.f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 1);
    __VERIFIER_assert(vstrtold == (long double)(0.L));
  }
  { const char *s = "0x1p-";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 3);
    __VERIFIER_assert(vstrtod == (double)(1.));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 3);
    __VERIFIER_assert(vstrtof == (float)(1.f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 3);
    __VERIFIER_assert(vstrtold == (long double)(1.L));
  }
}
