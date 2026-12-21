// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 2
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The local's address escapes through a callee's integer return, without
// provenance capture. Its physical extent still ends when publish returns.
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
uintptr_t previous;
int hit;
__attribute__((noinline)) uintptr_t address(const void *p) {
  return (uintptr_t)p;
}
__attribute__((noinline)) void publish(void) {
  int local = 7;
  uintptr_t current = address(&local);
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
