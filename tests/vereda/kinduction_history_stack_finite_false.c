// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 3
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A complete base case must also permit stack reuse. Distinct physical
// addresses for expired calls could incorrectly prove this finite program.
#include <stdint.h>
extern void reach_error(void);
uintptr_t previous;
__attribute__((noinline)) void publish(void) {
  int local = 7;
  uintptr_t current = (uintptr_t)&local;
  if (previous == current)
    reach_error();
  previous = current;
}
int main(void) {
  publish();
  publish();
  return 0;
}
