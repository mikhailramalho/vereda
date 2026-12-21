// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 2
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Native execution reuses the slot between calls. The arbitrary step must
// allow this even between two concrete calls within the same iteration.
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
uintptr_t previous;
int hit;
__attribute__((noinline)) void publish(void) {
  int local = 7;
  if ((uintptr_t)&local == previous)
    hit = 1;
  previous = (uintptr_t)&local;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    hit = 0;
    publish();
    publish();
    if (hit)
      reach_error();
  }
  return 0;
}
