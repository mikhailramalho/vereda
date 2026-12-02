// Under FENV_ACCESS OFF clang emits plain operations, which still round in
// the mode fesetround set, as hardware does: each one under each mode, with
// the values a native run (gcc -O0) gives, first with the mode known, so
// that the operations fold, then with any of the four (#524).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <fenv.h>
#include <math.h>
#pragma STDC FENV_ACCESS OFF
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

struct ops {
  float add, sub, mul, div, trunc, si, ui, sq, fm, ri, nb;
};
static const int modes[4] = {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO};
static const struct ops want[4] = {
    {0x1.000002p+0f, -0x1.000002p+0f, -0x1.000004p+0f, 0x1.555556p-1f, -0x1.555556p-2f,
     0x1p+24f, 0x1p+32f, 0x1.6a09e6p+0f, -0x1p-22f, 0x1p+1f, -0x1p+1f},
    {0x1p+0f, -0x1.000002p+0f, -0x1.000006p+0f, 0x1.555554p-1f, -0x1.555556p-2f, 0x1p+24f,
     0x1.fffffep+31f, 0x1.6a09e6p+0f, -0x1.000002p-22f, 0x1p+1f, -0x1.8p+1f},
    {0x1.000002p+0f, -0x1p+0f, -0x1.000004p+0f, 0x1.555556p-1f, -0x1.555554p-2f,
     0x1.000002p+24f, 0x1p+32f, 0x1.6a09e8p+0f, -0x1p-22f, 0x1.8p+1f, -0x1p+1f},
    {0x1p+0f, -0x1p+0f, -0x1.000004p+0f, 0x1.555554p-1f, -0x1.555554p-2f, 0x1p+24f,
     0x1.fffffep+31f, 0x1.6a09e6p+0f, -0x1p-22f, 0x1p+1f, -0x1p+1f}};

static void check(int i) {
  volatile float one = 1.0f, tiny = 0x1.8p-24f, two = 2.0f, three = 3.0f, near1 = 0x1.000002p0f,
                 half = 2.5f;
  volatile double third = -0x1.5555555555555p-2;
  volatile int big = 16777217;
  volatile unsigned top = 4294967295u;
  fesetround(modes[i]);
  struct ops r;
  r.add = one + tiny;
  r.sub = -one - tiny;
  r.mul = -near1 * near1;
  r.div = two / three;
  r.trunc = (float)third;
  r.si = (float)big;
  r.ui = (float)top;
  r.sq = sqrtf(two);
  r.fm = fmaf(-near1, near1, one);
  r.ri = rintf(half);
  r.nb = nearbyintf(-half);
  const struct ops *w = &want[i];
  __VERIFIER_assert(r.add == w->add);
  __VERIFIER_assert(r.sub == w->sub);
  __VERIFIER_assert(r.mul == w->mul);
  __VERIFIER_assert(r.div == w->div);
  __VERIFIER_assert(r.trunc == w->trunc);
  __VERIFIER_assert(r.si == w->si);
  __VERIFIER_assert(r.ui == w->ui);
  __VERIFIER_assert(r.sq == w->sq);
  __VERIFIER_assert(r.fm == w->fm);
  __VERIFIER_assert(r.ri == w->ri);
  __VERIFIER_assert(r.nb == w->nb);
}

int main(void) {
  check(0);
  check(1);
  check(2);
  check(3);
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i < 4);
  check(i);
  return 0;
}
