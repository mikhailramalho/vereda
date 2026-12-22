// RUN: -m32 --max-k-step 3 -DT=uint8_t --termination --prune-const-writes
// RUN: -m32 --max-k-step 3 -DT=uint16_t --termination --prune-const-writes
// RUN: -m32 --max-k-step 3 -DT=uint32_t --termination --prune-const-writes
// RUN: -m32 --max-k-step 3 -DT=uint64_t --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 -DT=uint8_t --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 -DT=uint16_t --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 -DT=uint32_t --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 -DT=uint64_t --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// A callee reads and decreases a global array element.
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
static T a[2];
__attribute__((noinline)) static void step(void) {
  a[1] -= 2;
  if (__VERIFIER_nondet_int())
    a[1] += 1;
}
int main(void) {
  a[1] = 101;
  while (a[1] > 1)
    step();
  return 0;
}
