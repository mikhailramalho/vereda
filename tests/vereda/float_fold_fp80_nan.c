// A long double (x86_fp80) operation on constants with one NaN operand
// folds to the NaN x87 gives (#603): that operand with its quiet bit set,
// sign and payload kept. Each value is what gcc -O0 gives on x86-64, and
// what the bit-vector encoding gives for the same operands when they are
// not constants. A double NaN extended to long double folds with --fp2bv
// only, where its bits are known.
// RUN: --dump-smt-only
// RUN: --dump-smt-only --fp2bv -DFP2BV
// EXPECT: ^\(assert false\)\n\(check-sat\)
#include <math.h>
#include <stdint.h>
#include <string.h>
extern void __VERIFIER_assert(int);
union ld {
  long double x;
  struct {
    uint64_t sig;
    uint16_t se;
  } b;
};
static int is(long double x, uint16_t se, uint64_t sig) {
  union ld u;
  memset(&u, 0, sizeof u);
  u.x = x;
  return u.b.se == se && u.b.sig == sig;
}
long double one, two, qa, qb, sa, sb;
double ds;
float fq;
void init(void) {
  one = 1.0L;
  two = 2.0L;
  qa = __builtin_nanl("5");
  qb = -__builtin_nanl("9");
  sa = __builtin_nansl("3");
  sb = -__builtin_nansl("7");
  ds = -__builtin_nans("7");
  fq = __builtin_nanf("0x7ffff");
}
int main(void) {
  init();
  __VERIFIER_assert(is(qa + one, 0x7fff, 0xc000000000000005ull));
  __VERIFIER_assert(is(one * qb, 0xffff, 0xc000000000000009ull));
  __VERIFIER_assert(is(sa - one, 0x7fff, 0xc000000000000003ull));
  __VERIFIER_assert(is(sb / two, 0xffff, 0xc000000000000007ull));
  __VERIFIER_assert(is(fmodl(sb, two), 0xffff, 0xc000000000000007ull));
  __VERIFIER_assert(is(sqrtl(sb), 0xffff, 0xc000000000000007ull));
  __VERIFIER_assert(is(sqrtl(qa), 0x7fff, 0xc000000000000005ull));
  __VERIFIER_assert(is(floorl(sa), 0x7fff, 0xc000000000000003ull));
  __VERIFIER_assert(is(rintl(qb), 0xffff, 0xc000000000000009ull));
  __VERIFIER_assert(is(roundl(sb), 0xffff, 0xc000000000000007ull));
  __VERIFIER_assert(is(nextafterl(sa, one), 0x7fff, 0xc000000000000003ull));
  __VERIFIER_assert(isnan(qa * two) && qa * two != one && !(sb + one < one));
#ifdef FP2BV
  __VERIFIER_assert(is(ds, 0xffff, 0xc000000000003800ull));
  __VERIFIER_assert(is(fq, 0x7fff, 0xc7ffff0000000000ull));
#endif
  return 0;
}
