// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 2
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Address observations need not contain ptrtoint: representation bytes may
// be copied from a saved pointer before the containing activation returns.
#include <stdint.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
uintptr_t previous;
int hit;
__attribute__((noinline)) void publish(void) {
  int local = 7;
  int *pointer = &local;
  uintptr_t address;
  memcpy(&address, &pointer, sizeof(address));
  if (address == previous)
    hit = 1;
  previous = address;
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
