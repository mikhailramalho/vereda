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
// The second outer visit can stall inside the inner loop.
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  T x = 100;
  while (x > 1) {
    T y = x;
    while (y > 1)
      y -= x == 98 ? 0 : 2;
    x -= __VERIFIER_nondet_int() ? 2 : 1;
  }
  return 0;
}
