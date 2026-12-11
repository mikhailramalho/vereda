#include <stdlib.h>
#include <fenv.h>
#include <errno.h>
#include <float.h>
#include <math.h>
#pragma STDC FENV_ACCESS ON
_Noreturn void reach_error(void) { abort(); }
#define CHECK(c) do { if (!(c)) reach_error(); } while (0)

/* Safe twins check the fallback contract. Failing twins exclude the actual
   glibc result, so a counterexample checks that this result remains possible. */
#define DECIMAL(FN, TYPE, UPPER, LOW) do { \
  char *end; errno = 0; \
  TYPE v = FN((BUG == 2 && MODE == FE_DOWNWARD) ? "-0.3" : (NEGATIVE ? "-0.1" : "0.1"), &end); \
  CHECK(*end == 0 && errno == 0); \
  CHECK(NEGATIVE ? (v < 0 && isfinite(v)) : (v > 0 && isfinite(v))); \
  TYPE expected = (MODE == FE_DOWNWARD || MODE == FE_TOWARDZERO) ? LOW : UPPER; \
  if (NEGATIVE) expected = -((MODE == FE_UPWARD || MODE == FE_TOWARDZERO) ? LOW : UPPER); \
  actual = actual && v == expected; \
} while (0)
#define OVERFLOW(FN, TYPE, TEXT, MAXIMUM) do { \
  char *end; errno = 0; TYPE v = FN(TEXT, &end); \
  CHECK(*end == 0); \
  CHECK(NEGATIVE ? v < 0 : v > 0); \
  CHECK(errno == 0 || errno == ERANGE); \
  TYPE expected = (MODE == FE_TOWARDZERO || (NEGATIVE ? MODE == FE_UPWARD : MODE == FE_DOWNWARD)) ? MAXIMUM : INFINITY; \
  actual = actual && v == (NEGATIVE ? -expected : expected) && errno == ERANGE; \
} while (0)
int main(void) {
  CHECK(fesetround(MODE) == 0);
  CHECK(fegetround() == MODE);
  int actual = 1;
#if BUG == 3
#if NEGATIVE
  OVERFLOW(strtof, float, "-0x2p127", FLT_MAX);
  OVERFLOW(strtod, double, "-0x2p1023", DBL_MAX);
  OVERFLOW(strtold, long double, "-0x2p16383", LDBL_MAX);
#else
  OVERFLOW(strtof, float, "0x2p127", FLT_MAX);
  OVERFLOW(strtod, double, "0x2p1023", DBL_MAX);
  OVERFLOW(strtold, long double, "0x2p16383", LDBL_MAX);
#endif
#else
#if BUG == 2 && MODE == FE_DOWNWARD
  /* 0.3's nearest double is below the exact magnitude: negation after
     nearest rounding therefore misses the downward negative result. */
  DECIMAL(strtof, float, 0x1.333334p-2f, 0x1.333332p-2f);
  DECIMAL(strtod, double, 0x1.3333333333334p-2, 0x1.3333333333333p-2);
  DECIMAL(strtold, long double, 0x9.99999999999999ap-5L, 0x9.999999999999999p-5L);
#else
  DECIMAL(strtof, float, 0x1.99999ap-4f, 0x1.999998p-4f);
  DECIMAL(strtod, double, 0x1.999999999999ap-4, 0x1.9999999999999p-4);
  DECIMAL(strtold, long double, 0xc.ccccccccccccccdp-7L, 0xc.cccccccccccccccp-7L);
#endif
#endif
#if FAIL
  CHECK(!actual);
#endif
  return 0;
}
