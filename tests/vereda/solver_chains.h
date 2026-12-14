// The opposite branch in the single-property query regressions.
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
