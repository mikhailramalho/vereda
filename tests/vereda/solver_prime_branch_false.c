// RUN: -m32 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp
// RUN: -m64 --no-summarize-array-loops --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: FAILED +\[main\.assertion\.2\]
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 2 not checked$
// EXPECT: ^VERIFICATION FAILED$
// Finding y = 5 must not require proving that the prime has no nontrivial
// factorization. The product of two unsigned 32-bit inputs fits in 64 bits.
#include <stdlib.h>
void reach_error(void) { abort(); }
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  if (__VERIFIER_nondet_int()) {
    unsigned a = __VERIFIER_nondet_uint();
    unsigned b = __VERIFIER_nondet_uint();
    if (a > 1 && b > 1 && (unsigned long long)a * b == 1099511627791ULL)
      reach_error();
  } else {
    unsigned y = __VERIFIER_nondet_uint();
    if (y == 5)
      reach_error();
  }
  unsigned n = __VERIFIER_nondet_uint() & 3;
  while (n)
    --n;
  return 0;
}
