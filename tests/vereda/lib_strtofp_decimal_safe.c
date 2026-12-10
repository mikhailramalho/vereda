// RUN: --unwind 64
// RUN: -m32 --unwind 64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char *e;
  { const char *s = "  -123.456!";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 10);
    __VERIFIER_assert(vstrtod == (double)(-123.456));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 10);
    __VERIFIER_assert(vstrtof == (float)(-123.456f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 10);
    __VERIFIER_assert(vstrtold == (long double)(-123.456L));
  }
  { const char *s = "0.3";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 3);
    __VERIFIER_assert(vstrtod == (double)(0.3));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 3);
    __VERIFIER_assert(vstrtof == (float)(0.3f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 3);
    __VERIFIER_assert(vstrtold == (long double)(0.3L));
  }
  { const char *s = ".5";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 2);
    __VERIFIER_assert(vstrtod == (double)(.5));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 2);
    __VERIFIER_assert(vstrtof == (float)(.5f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 2);
    __VERIFIER_assert(vstrtold == (long double)(.5L));
  }
  { const char *s = "1.";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 2);
    __VERIFIER_assert(vstrtod == (double)(1.));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 2);
    __VERIFIER_assert(vstrtof == (float)(1.f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 2);
    __VERIFIER_assert(vstrtold == (long double)(1.L));
  }
  { const char *s = "1.5e-3x";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 6);
    __VERIFIER_assert(vstrtod == (double)(1.5e-3));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 6);
    __VERIFIER_assert(vstrtof == (float)(1.5e-3f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 6);
    __VERIFIER_assert(vstrtold == (long double)(1.5e-3L));
  }
  { const char *s = "25E+2";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 5);
    __VERIFIER_assert(vstrtod == (double)(2500.));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 5);
    __VERIFIER_assert(vstrtof == (float)(2500.f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 5);
    __VERIFIER_assert(vstrtold == (long double)(2500.L));
  }
  { const char *s = "1e+";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 1);
    __VERIFIER_assert(vstrtod == (double)(1.));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 1);
    __VERIFIER_assert(vstrtof == (float)(1.f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 1);
    __VERIFIER_assert(vstrtold == (long double)(1.L));
  }
  { const char *s = "0e400";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 5);
    __VERIFIER_assert(vstrtod == (double)(0.));
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 5);
    __VERIFIER_assert(vstrtof == (float)(0.f));
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 5);
    __VERIFIER_assert(vstrtold == (long double)(0.L));
  }
}
