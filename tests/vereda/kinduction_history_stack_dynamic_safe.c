// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 3 --no-scalar-reachability
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 3 --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// A runtime-sized alloca is fresh for each call and dead on return. Its
// extent is symbolic in the ordinary memory model; no constant size is needed.
#include <alloca.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char *saved;
__attribute__((noinline)) void publish(void) {
  unsigned n = 1 + (__VERIFIER_nondet_uint() & 15);
  unsigned char *buffer = alloca(n);
  buffer[0] = 3;
  saved = buffer;
  if (*saved != 3)
    reach_error();
}
int main(void) {
  while (__VERIFIER_nondet_uint())
    publish();
  return 0;
}
