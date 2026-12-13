// RUN: -m32 --no-summarize-array-loops --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp
// EXPECT: FAILED +\[main\.assertion\.1\]
// EXPECT: ^VERIFICATION FAILED$
// The first input assignment suffices. Including the other arm in its
// query would bit-blast three chains of 200 dependent 64-bit products.
#include <stdlib.h>
void reach_error(void) { abort(); }
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned long long __VERIFIER_nondet_ulonglong(void);

#define ROUND x = x * x + 0x9e3779b97f4a7c15ULL; x ^= x >> 29;
#define TEN ROUND ROUND ROUND ROUND ROUND ROUND ROUND ROUND ROUND ROUND
#define HUNDRED TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN
#define CHECK_CHAIN(target) {                          \
    unsigned long long x = __VERIFIER_nondet_ulonglong(); \
    HUNDRED HUNDRED                                    \
    if (x == (target))                                 \
      reach_error();                                   \
  }

int main(void) {
  if (__VERIFIER_nondet_int()) {
    unsigned y = __VERIFIER_nondet_uint();
    if (y == 5)
      reach_error();
  } else {
    CHECK_CHAIN(12345)
    CHECK_CHAIN(777)
    CHECK_CHAIN(4242)
  }
  unsigned n = __VERIFIER_nondet_uint() & 3;
  while (n)
    --n;
  return 0;
}
