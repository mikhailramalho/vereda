// Optional exhaustive native oracle; not part of the default test suite.
// Extract the actual model helpers and build as described in
// docs/survey/2026-12-05-logf-caller-rounding.md.
#include <fenv.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#pragma STDC FENV_ACCESS ON
extern double model_logf_value(float);
static const int modes[4] = {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD,
                             FE_TOWARDZERO};
static unsigned long long count[4], differences[4], bad[4];
static unsigned maximum[4];
static unsigned ordered(unsigned u) {
  return u & 0x80000000 ? ~u : u | 0x80000000;
}
__attribute__((noinline)) static float converted(double x) {
  volatile float y = x;
  return y;
}
static void check(uint32_t input, double approximation, unsigned mode,
                  int print) {
  union {
    uint32_t u;
    float f;
  } x = {.u = input}, a = {.f = converted(approximation)}, b = {.f = logf(x.f)};
  ++count[mode];
  if (print)
    printf("control mode%u fe%d input%08x model%08x glibc%08x\n", mode,
           fegetround(), input, a.u, b.u);
  if (a.u == b.u || (isnan(a.f) && isnan(b.f)))
    return;
  unsigned p = ordered(a.u), q = ordered(b.u), ulp = p > q ? p - q : q - p;
  if (differences[mode] < 12)
    printf("diff mode%u input%08x model%08x glibc%08x ulp%u\n", mode, input,
           a.u, b.u, ulp);
  ++differences[mode];
  if (ulp > maximum[mode])
    maximum[mode] = ulp;
  if (ulp > 1 || isnan(a.f) != isnan(b.f) || isinf(a.f) != isinf(b.f) ||
      (a.f == 0 && b.f == 0 && a.u != b.u))
    ++bad[mode];
}
int main(int argc, char **argv) {
  if (argc != 4)
    return 2;
  uint64_t first = strtoull(argv[1], 0, 0), end = strtoull(argv[2], 0, 0),
           stride = strtoull(argv[3], 0, 0);
  if (!stride || first > end || end > (1ULL << 32))
    return 2;
  enum { N = 65536 };
  double *values = malloc(N * sizeof(*values));
  uint32_t *inputs = malloc(N * sizeof(*inputs));
  if (!values || !inputs)
    return 2;
  for (uint64_t j = first; j < end;) {
    unsigned n = 0;
    fesetround(FE_TONEAREST);
    while (n < N && j < end) {
      union {
        uint32_t u;
        float f;
      } x = {.u = (uint32_t)j};
      inputs[n] = x.u;
      values[n++] = model_logf_value(x.f);
      j += stride;
    }
    for (unsigned m = 0; m < 4; m++) {
      fesetround(modes[m]);
      for (unsigned i = 0; i < n; i++)
        check(inputs[i], values[i], m, 0);
      if (fegetround() != modes[m])
        return 3;
    }
  }
  if (stride > 1) {
    static const uint32_t controls[] = {
        0x3f7fffff, 0x3f800000, 0x3f800001, 1,          0x007fffff, 0x00800000,
        0x00800001, 0x7f7fffff, 0x3f000000, 0x40000000, 0,          0x80000000,
        0xbf800000, 0x7f800000, 0xff800000, 0x7fc00000, 0x7f800001};
    for (unsigned i = 0; i < sizeof(controls) / sizeof(*controls); i++) {
      union {
        uint32_t u;
        float f;
      } x = {.u = controls[i]};
      fesetround(FE_TONEAREST);
      double value = model_logf_value(x.f);
      for (unsigned m = 0; m < 4; m++) {
        fesetround(modes[m]);
        check(x.u, value, m, 1);
      }
    }
  }
  int fail = 0;
  for (unsigned m = 0; m < 4; m++) {
    printf("summary mode%u count%llu differences%llu maxulp%u bad%llu\n", m,
           count[m], differences[m], maximum[m], bad[m]);
    if (bad[m])
      fail = 1;
  }
  free(values);
  free(inputs);
  return fail;
}
