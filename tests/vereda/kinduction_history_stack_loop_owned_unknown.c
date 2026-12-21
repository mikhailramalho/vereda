// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 3
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION (FAILED$|UNKNOWN)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Allocations in a callee's own loop are simultaneously live within that
// activation. They cannot use the dead-earlier-call summary rule at its header.
#include <alloca.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
__attribute__((noinline)) void publish(void) {
  unsigned n = 2 + __VERIFIER_nondet_uint();
  unsigned char *older = 0;
  for (unsigned i = 0; i < n; ++i) {
    unsigned char *current = alloca(1);
    *current = (unsigned char)__VERIFIER_nondet_uint();
    if (older && *older != *current)
      reach_error();
    older = current;
  }
}
int main(void) {
  while (__VERIFIER_nondet_uint())
    publish();
  return 0;
}
