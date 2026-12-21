// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 3
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Equal runtime sizes can reuse the same stack extent across concrete calls.
#include <stdint.h>
#include <alloca.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
uintptr_t previous;
int hit;
__attribute__((noinline)) void publish(void) {
  unsigned n = 1 + (__VERIFIER_nondet_uint() & 7);
  unsigned char *buffer = alloca(n);
  buffer[0] = 3;
  uintptr_t current = (uintptr_t)buffer;
  if (current == previous)
    hit = 1;
  previous = current;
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
