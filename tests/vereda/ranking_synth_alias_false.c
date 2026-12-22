// RUN: -m32 --max-k-step 3 -DT=uint8_t --termination --prune-const-writes
// RUN: -m32 --max-k-step 3 -DT=uint16_t --termination --prune-const-writes
// RUN: -m32 --max-k-step 3 -DT=uint32_t --termination --prune-const-writes
// RUN: -m32 --max-k-step 3 -DT=uint64_t --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 -DT=uint8_t --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 -DT=uint16_t --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 -DT=uint32_t --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 -DT=uint64_t --termination --prune-const-writes
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// A write through the second alias can undo the first.
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
static T x;
__attribute__((noinline)) static void step(T *p, T *q) {
  T old = *p;
  *p = old - 1;
  if (__VERIFIER_nondet_int())
    *q = old;
}
int main(void) {
  x = 101;
  while (x > 1)
    step(&x, &x);
  return 0;
}
