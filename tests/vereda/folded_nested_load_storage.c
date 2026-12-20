// RUN: --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Child visits must not enlarge an enclosing activation's extension allowance.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static const unsigned table[4096] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
static volatile unsigned result;
int main(void) {
  unsigned acc = 0;
  for (unsigned i = 0; i < 1000000; ++i) {
    unsigned sum = 0;
    for (unsigned j = 0; j < 4096; ++j) sum += table[j] * i;
    acc ^= sum;
  }
  result = acc;
  unsigned y = __VERIFIER_nondet_uint();
  while (y < 10) ++y;
  __VERIFIER_assert(y >= 10);
  return 0;
}
#ifdef VEREDA_NATIVE
#include <stdlib.h>
unsigned __VERIFIER_nondet_uint(void) { return 0; }
void __VERIFIER_assert(int c) { if (!c) abort(); }
#endif
