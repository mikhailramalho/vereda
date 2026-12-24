// RUN: -m32 --property unreach-call --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --k-induction --max-k-step 1
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Both updates preserve the dot product, even when unsigned values wrap.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
#ifndef EXTRA
#define EXTRA 0
#endif
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  unsigned u = __VERIFIER_nondet_uint(), v = __VERIFIER_nondet_uint();
  unsigned k = x * u + y * v;
  for (;;) {
    if (x * u + y * v != k)
      reach_error();
    if (__VERIFIER_nondet_uint()) {
      x -= y;
      v += u;
    } else {
      y -= x;
      u += v + EXTRA;
    }
  }
}
