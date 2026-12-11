// RUN: --unwind 64
// RUN: -m32 --unwind 64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char *e;
  { const char *s = "NaN(tag_09)!";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 11);
    __VERIFIER_assert(vstrtod != vstrtod);
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 11);
    __VERIFIER_assert(vstrtof != vstrtof);
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 11);
    __VERIFIER_assert(vstrtold != vstrtold);
  }
  { const char *s = "nan()";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 5);
    __VERIFIER_assert(vstrtod != vstrtod);
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 5);
    __VERIFIER_assert(vstrtof != vstrtof);
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 5);
    __VERIFIER_assert(vstrtold != vstrtold);
  }
  { const char *s = "-NAN(bad!)";
    double vstrtod = strtod(s, &e);
    __VERIFIER_assert(e == s + 4);
    __VERIFIER_assert(vstrtod != vstrtod);
    float vstrtof = strtof(s, &e);
    __VERIFIER_assert(e == s + 4);
    __VERIFIER_assert(vstrtof != vstrtof);
    long double vstrtold = strtold(s, &e);
    __VERIFIER_assert(e == s + 4);
    __VERIFIER_assert(vstrtold != vstrtold);
  }
}
