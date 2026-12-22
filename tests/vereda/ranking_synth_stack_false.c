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
// An update through a callee can leave the cell unchanged.
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
__attribute__((noinline)) static void update(T *p) {
  *p -= __VERIFIER_nondet_int() ? 0 : 1;
}
int main(void) {
  T a[2] = {0, 101};
  while (a[1] > 1)
    update(&a[1]);
  return 0;
}
