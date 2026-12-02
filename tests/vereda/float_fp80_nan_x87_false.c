// float_fp80_nan_x87.c with the bits x87 does not give, each the result of a
// plausible wrong rule (a positive default NaN, the subtrahend's sign
// flipped, the first of two NaNs, a signalling NaN over a quiet one, the
// negative of two equal NaNs, a NaN not quieted, a non-canonical operand as a
// NaN): each assertion fails.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 10 checked, 0 passed, 10 failed, 0 not checked
#include <math.h>
#include <stdint.h>
#include <string.h>
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
extern uint64_t __VERIFIER_nondet_ulong(void);
union ld {
  long double x;
  struct {
    uint64_t sig;
    uint16_t se;
  } b;
};
// sig's bits, which the walk cannot fold: m ^ (m >> 7) is one to one.
static long double mk(uint16_t se, uint64_t sig) {
  uint64_t m = __VERIFIER_nondet_ulong();
  __VERIFIER_assume((m ^ (m >> 7)) == (sig ^ (sig >> 7)));
  union ld u;
  memset(&u, 0, sizeof u);
  u.b.se = se;
  u.b.sig = m;
  return u.x;
}
static int is(long double x, uint16_t se, uint64_t sig) {
  union ld u;
  memset(&u, 0, sizeof u);
  u.x = x;
  return u.b.se == se && u.b.sig == sig;
}
int main(void) {
  long double zero = mk(0, 0), one = mk(0x3fff, 0x8000000000000000ull);
  long double mone = mk(0xbfff, 0x8000000000000000ull);
  long double inf = mk(0x7fff, 0x8000000000000000ull);
  long double qa = mk(0x7fff, 0xc000000000000005ull), qan = mk(0xffff, 0xc000000000000005ull);
  long double qb = mk(0xffff, 0xc000000000000009ull);
  long double sa = mk(0x7fff, 0x8000000000000003ull), sb = mk(0xffff, 0x8000000000000007ull);
  long double sc = mk(0x7fff, 0x8000000000000009ull);
  long double pnan = mk(0x7fff, 5);
  __VERIFIER_assert(is(zero / zero, 0x7fff, 0xc000000000000000ull));
  __VERIFIER_assert(is(sqrtl(mone), 0x7fff, 0xc000000000000000ull));
  __VERIFIER_assert(is(fmodl(inf, one), 0x7fff, 0xc000000000000000ull));
  __VERIFIER_assert(is(one - qa, 0xffff, 0xc000000000000005ull));
  __VERIFIER_assert(is(qa + qb, 0x7fff, 0xc000000000000005ull));
  __VERIFIER_assert(is(sc + qa, 0x7fff, 0xc000000000000009ull));
  __VERIFIER_assert(is(qan + qa, 0xffff, 0xc000000000000005ull));
  __VERIFIER_assert(is(sa * sb, 0xffff, 0x8000000000000007ull));
  __VERIFIER_assert(is(pnan + one, 0x7fff, 0xc000000000000000ull));
  __VERIFIER_assert(is(pnan + qa, 0x7fff, 0xc000000000000005ull));
  return 0;
}
