// The NaN each long double (x86_fp80) operation gives is x87's (#605), with
// operands the walk cannot fold: an invalid operation gives the negative
// default NaN; one NaN operand gives that NaN quieted, sign and payload kept,
// whichever side it is on; of two NaNs, a quiet one wins over a signalling
// one, then the larger significand, then the positive one; a non-canonical
// operand (pseudo-NaN, pseudo-infinity, unnormal) is invalid. Each value is
// what gcc -O0 gives on x86-64 (x87 fadd/fsub/fmul/fdiv, glibc's sqrtl,
// fmodl, floorl, rintl).
// RUN: --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
#define DEF(x) is(x, 0xffff, 0xc000000000000000ull)
int main(void) {
  long double zero = mk(0, 0), one = mk(0x3fff, 0x8000000000000000ull);
  long double mone = mk(0xbfff, 0x8000000000000000ull);
  long double inf = mk(0x7fff, 0x8000000000000000ull);
  long double minf = mk(0xffff, 0x8000000000000000ull);
  long double qa = mk(0x7fff, 0xc000000000000005ull), qan = mk(0xffff, 0xc000000000000005ull);
  long double qb = mk(0xffff, 0xc000000000000009ull);
  long double sa = mk(0x7fff, 0x8000000000000003ull), sb = mk(0xffff, 0x8000000000000007ull);
  long double sc = mk(0x7fff, 0x8000000000000009ull);
  long double pnan = mk(0x7fff, 5), pinf = mk(0x7fff, 0), unnormal = mk(0x3fff, 1ull << 62);
  __VERIFIER_assert(DEF(zero / zero));
  __VERIFIER_assert(DEF(inf - inf));
  __VERIFIER_assert(DEF(inf * zero));
  __VERIFIER_assert(DEF(minf + inf));
  __VERIFIER_assert(DEF(inf / inf));
  __VERIFIER_assert(DEF(sqrtl(mone)));
  __VERIFIER_assert(DEF(sqrtl(minf)));
  __VERIFIER_assert(DEF(fmodl(one, zero)));
  __VERIFIER_assert(DEF(fmodl(inf, one)));
  __VERIFIER_assert(is(qa + one, 0x7fff, 0xc000000000000005ull));
  __VERIFIER_assert(is(one - qa, 0x7fff, 0xc000000000000005ull));
  __VERIFIER_assert(is(one - qb, 0xffff, 0xc000000000000009ull));
  __VERIFIER_assert(is(one / sb, 0xffff, 0xc000000000000007ull));
  __VERIFIER_assert(is(sa * one, 0x7fff, 0xc000000000000003ull));
  __VERIFIER_assert(is(fmodl(one, qb), 0xffff, 0xc000000000000009ull));
  __VERIFIER_assert(is(sqrtl(sb), 0xffff, 0xc000000000000007ull));
  __VERIFIER_assert(is(floorl(sa), 0x7fff, 0xc000000000000003ull));
  __VERIFIER_assert(is(rintl(qb), 0xffff, 0xc000000000000009ull));
  __VERIFIER_assert(is(sc + qa, 0x7fff, 0xc000000000000005ull));
  __VERIFIER_assert(is(qa - sc, 0x7fff, 0xc000000000000005ull));
  __VERIFIER_assert(is(qa + qb, 0xffff, 0xc000000000000009ull));
  __VERIFIER_assert(is(qa - qb, 0xffff, 0xc000000000000009ull));
  __VERIFIER_assert(is(sa * sb, 0xffff, 0xc000000000000007ull));
  __VERIFIER_assert(is(qan + qa, 0x7fff, 0xc000000000000005ull));
  __VERIFIER_assert(is(qa / qan, 0x7fff, 0xc000000000000005ull));
  __VERIFIER_assert(DEF(pnan + one));
  __VERIFIER_assert(DEF(one - pnan));
  __VERIFIER_assert(DEF(pinf * one));
  __VERIFIER_assert(DEF(unnormal + one));
  __VERIFIER_assert(DEF(pnan + qa));
  __VERIFIER_assert(DEF(sqrtl(pnan)));
  __VERIFIER_assert(DEF(floorl(unnormal)));
  return 0;
}
