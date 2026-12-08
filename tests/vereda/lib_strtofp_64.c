// All floating conversions leave a dereferenceable end, even from a past-end initial value.
// RUN: -m64 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
#include <errno.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
extern float __strtof_internal(const char *, char **, int);
extern double __strtod_internal(const char *, char **, int);
extern long double __strtold_internal(const char *, char **, int);

static void convert(const char *s, char **e) {
  switch ((unsigned)__VERIFIER_nondet_int() % 6) {
  case 0: { volatile float v = strtof(s, e); (void)v; break; }
  case 1: { volatile double v = strtod(s, e); (void)v; break; }
  case 2: { volatile long double v = strtold(s, e); (void)v; break; }
  case 3: { volatile float v = __strtof_internal(s, e, 0); (void)v; break; }
  case 4: { volatile double v = __strtod_internal(s, e, 0); (void)v; break; }
  default: { volatile long double v = __strtold_internal(s, e, 0); (void)v; break; }
  }
}

int main(void) {
  char s[] = "1.5";
  char *e = s + sizeof s;
  convert(s, &e);
  __VERIFIER_assert(e >= s && e <= s + 3);
  volatile char c = *e;
  (void)c;
  __VERIFIER_assert(errno == 0 || errno == ERANGE);
  convert(s, NULL);
  char empty[] = "";
  convert(empty, &e);
  __VERIFIER_assert(e == empty);
  return *e;
}
