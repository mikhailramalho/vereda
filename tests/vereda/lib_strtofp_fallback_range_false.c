// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <errno.h>
#include <math.h>

_Noreturn void reach_error(void) { abort(); }
#define CHECK(c) do { if (!(c)) reach_error(); } while (0)

#define CONVERT(FN, TYPE) do { \
  const char *inputs[] = {"3.14159265358979323846", "1e30", \
                          "-3.14159265358979323846", "-1e30"}; \
  for (int i = 0; i < 4; ++i) { \
    char *end; \
    errno = 0; \
    TYPE v = FN(inputs[i], &end); \
    CHECK(errno == ERANGE && *end == 0); \
    CHECK(isfinite(v) && v != 0); \
    CHECK(i < 2 ? v > 0 : v < 0); \
    errno = EDOM; \
    v = FN(inputs[i], 0); \
    CHECK(errno == EDOM && isfinite(v) && v != 0); \
  } \
} while (0)

int main(void) {
  CONVERT(strtof, float);
  CONVERT(strtod, double);
  CONVERT(strtold, long double);
  CHECK(strtof("1e-40", 0) > 0);
  CHECK(strtod("1e-320", 0) > 0);
  CHECK(strtold("1e-4940", 0) > 0);
  return 0;
}
