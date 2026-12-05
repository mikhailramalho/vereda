// Native oracle for the logf model. Link model_logf, extracted unchanged
// from models/math.c with only its function name replaced, and system libm.
// Arguments: first bit pattern, exclusive end (up to 2^32), stride, mode
// (0 nearest, 1 downward, 2 upward, 3 toward zero). NaN payloads are ignored.
#include <fenv.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#pragma STDC FENV_ACCESS ON
extern float model_logf(float);
static unsigned long long mismatches, count;
static void check(uint32_t bits) {
  union { uint32_t u; float f; } x = {.u = bits}, model, native;
  model.f = model_logf(x.f);
  native.f = logf(x.f);
  ++count;
  if (model.u != native.u && !(isnan(model.f) && isnan(native.f))) {
    if (mismatches < 8)
      printf("input %08x model %08x glibc %08x\n", bits, model.u, native.u);
    ++mismatches;
  }
}
int main(int argc, char **argv) {
  if (argc != 5)
    return 2;
  uint64_t first = strtoull(argv[1], 0, 0), end = strtoull(argv[2], 0, 0);
  uint64_t stride = strtoull(argv[3], 0, 0);
  unsigned mode = strtoul(argv[4], 0, 0);
  int modes[] = {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO};
  if (first > end || end > (UINT64_C(1) << 32) || !stride ||
      stride > (UINT64_C(1) << 32) || mode >= 4 || fesetround(modes[mode]))
    return 2;
  clock_t begin = clock();
  for (uint64_t i = first; i < end; i += stride)
    check((uint32_t)i);
  if (stride > 1) {
    static const uint32_t edges[] = {
        0, 0x80000000, 1, 0x007fffff, 0x00800000, 0x3f7fffff, 0x3f800000,
        0x3f800001, 0x7f7fffff, 0x7f800000, 0xff800000, 0x7fc00000,
        0x7f800001};
    for (unsigned i = 0; i < sizeof(edges) / sizeof(*edges); ++i)
      check(edges[i]);
  }
  printf("range %llu %llu stride %llu mode %u count %llu mismatches %llu "
         "cpu %.6f\n", (unsigned long long)first, (unsigned long long)end,
         (unsigned long long)stride, mode, count, mismatches,
         (double)(clock() - begin) / CLOCKS_PER_SEC);
  return mismatches ? 1 : 0;
}
