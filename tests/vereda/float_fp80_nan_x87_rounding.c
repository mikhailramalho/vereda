// Under fesetround, vereda.py compiles with -frounding-math, so long double
// operations are LLVM's constrained intrinsics; their NaNs are x87's too
// (#605), whatever the rounding. Each value is what gcc -O0 gives on x86-64.
// RUN: --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <fenv.h>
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
  fesetround(FE_UPWARD);
  long double zero = mk(0, 0), one = mk(0x3fff, 0x8000000000000000ull);
  long double mone = mk(0xbfff, 0x8000000000000000ull);
  long double qa = mk(0x7fff, 0xc000000000000005ull), qb = mk(0xffff, 0xc000000000000009ull);
  long double sb = mk(0xffff, 0x8000000000000007ull), pnan = mk(0x7fff, 5);
  __VERIFIER_assert(is(zero / zero, 0xffff, 0xc000000000000000ull));
  __VERIFIER_assert(is(sqrtl(mone), 0xffff, 0xc000000000000000ull));
  __VERIFIER_assert(is(one - qa, 0x7fff, 0xc000000000000005ull));
  __VERIFIER_assert(is(qa * qb, 0xffff, 0xc000000000000009ull));
  __VERIFIER_assert(is(pnan + one, 0xffff, 0xc000000000000000ull));
  __VERIFIER_assert(is(rintl(sb), 0xffff, 0xc000000000000007ull));
  return 0;
}
