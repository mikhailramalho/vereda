// floor, ceil, trunc, round, roundeven, rint and nearbyint of float and
// double constants fold as the walk reaches them (#590): the arguments are
// stored in init(), so clang cannot fold the calls, and every result here is
// glibc's, halfway cases, signed zeros, infinities and values next to 2^52
// (2^23 for float) included. All of it folds, so no formula is left.
// RUN: --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
#include <math.h>
extern double roundeven(double);
extern float roundevenf(float);
extern void __VERIFIER_assert(int);
double d[10];
float f[4];
void init(void) {
  d[0] = 0.5;
  d[1] = 1.5;
  d[2] = 2.5;
  d[3] = -0.5;
  d[4] = -2.5;
  d[5] = -0.0;
  d[6] = INFINITY;
  d[7] = -INFINITY;
  d[8] = 0x1.fffffffffffffp51; // 2^52 - 0.5
  d[9] = 0x1.0000000000001p52; // 2^52 + 1
  f[0] = 2.5f;
  f[1] = -0.5f;
  f[2] = 0x1.fffffep22f; // 2^23 - 0.5
  f[3] = 0x1.000002p23f; // 2^23 + 1
}
// Equal with the same sign, which tells -0 from +0.
static int same(double a, double b) { return a == b && !signbit(a) == !signbit(b); }
static int samef(float a, float b) { return a == b && !signbit(a) == !signbit(b); }
int main(void) {
  init();
  __VERIFIER_assert(same(floor(d[0]), 0.0) && same(ceil(d[0]), 1.0) && same(trunc(d[0]), 0.0) &&
                    same(round(d[0]), 1.0) && same(roundeven(d[0]), 0.0) &&
                    same(rint(d[0]), 0.0) && same(nearbyint(d[0]), 0.0));
  __VERIFIER_assert(same(floor(d[1]), 1.0) && same(ceil(d[1]), 2.0) && same(trunc(d[1]), 1.0) &&
                    same(round(d[1]), 2.0) && same(roundeven(d[1]), 2.0) &&
                    same(rint(d[1]), 2.0) && same(nearbyint(d[1]), 2.0));
  __VERIFIER_assert(same(floor(d[2]), 2.0) && same(ceil(d[2]), 3.0) && same(trunc(d[2]), 2.0) &&
                    same(round(d[2]), 3.0) && same(roundeven(d[2]), 2.0) &&
                    same(rint(d[2]), 2.0) && same(nearbyint(d[2]), 2.0));
  __VERIFIER_assert(same(floor(d[3]), -1.0) && same(ceil(d[3]), -0.0) &&
                    same(trunc(d[3]), -0.0) && same(round(d[3]), -1.0) &&
                    same(roundeven(d[3]), -0.0) && same(rint(d[3]), -0.0) &&
                    same(nearbyint(d[3]), -0.0));
  __VERIFIER_assert(same(floor(d[4]), -3.0) && same(ceil(d[4]), -2.0) &&
                    same(trunc(d[4]), -2.0) && same(round(d[4]), -3.0) &&
                    same(roundeven(d[4]), -2.0) && same(rint(d[4]), -2.0) &&
                    same(nearbyint(d[4]), -2.0));
  __VERIFIER_assert(same(floor(d[5]), -0.0) && same(ceil(d[5]), -0.0) &&
                    same(trunc(d[5]), -0.0) && same(round(d[5]), -0.0) &&
                    same(roundeven(d[5]), -0.0) && same(rint(d[5]), -0.0) &&
                    same(nearbyint(d[5]), -0.0));
  __VERIFIER_assert(floor(d[6]) == INFINITY && ceil(d[7]) == -INFINITY &&
                    trunc(d[6]) == INFINITY && round(d[7]) == -INFINITY &&
                    roundeven(d[6]) == INFINITY && rint(d[7]) == -INFINITY &&
                    nearbyint(d[6]) == INFINITY);
  __VERIFIER_assert(floor(d[8]) == 0x1.ffffffffffffep51 && ceil(d[8]) == 0x1p52 &&
                    trunc(d[8]) == 0x1.ffffffffffffep51 && round(d[8]) == 0x1p52 &&
                    roundeven(d[8]) == 0x1p52 && rint(d[8]) == 0x1p52 &&
                    nearbyint(d[8]) == 0x1p52);
  __VERIFIER_assert(floor(d[9]) == d[9] && ceil(d[9]) == d[9] && trunc(d[9]) == d[9] &&
                    round(d[9]) == d[9] && roundeven(d[9]) == d[9] && rint(d[9]) == d[9] &&
                    nearbyint(d[9]) == d[9]);
  __VERIFIER_assert(floorf(f[0]) == 2.0f && ceilf(f[0]) == 3.0f && truncf(f[0]) == 2.0f &&
                    roundf(f[0]) == 3.0f && roundevenf(f[0]) == 2.0f &&
                    rintf(f[0]) == 2.0f && nearbyintf(f[0]) == 2.0f);
  __VERIFIER_assert(samef(floorf(f[1]), -1.0f) && samef(ceilf(f[1]), -0.0f) &&
                    samef(truncf(f[1]), -0.0f) && samef(roundf(f[1]), -1.0f) &&
                    samef(roundevenf(f[1]), -0.0f) && samef(rintf(f[1]), -0.0f) &&
                    samef(nearbyintf(f[1]), -0.0f));
  __VERIFIER_assert(floorf(f[2]) == 0x1.fffffcp22f && ceilf(f[2]) == 0x1p23f &&
                    truncf(f[2]) == 0x1.fffffcp22f && roundf(f[2]) == 0x1p23f &&
                    roundevenf(f[2]) == 0x1p23f && rintf(f[2]) == 0x1p23f &&
                    nearbyintf(f[2]) == 0x1p23f);
  __VERIFIER_assert(floorf(f[3]) == f[3] && ceilf(f[3]) == f[3] && truncf(f[3]) == f[3] &&
                    roundf(f[3]) == f[3] && roundevenf(f[3]) == f[3] &&
                    rintf(f[3]) == f[3] && nearbyintf(f[3]) == f[3]);
  return 0;
}
