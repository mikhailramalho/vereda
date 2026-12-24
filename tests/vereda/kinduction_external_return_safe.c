// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Inductive step unavailable
// The fallback writes observed and returns a fresh scalar via sample.
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned long state;
static __attribute__((noinline)) void record(unsigned long value) { state = value; }
static __attribute__((noinline)) unsigned sample(unsigned (*callback)(unsigned *), unsigned *p) {
  return callback(p) & 1;
}
int main(void) {
  unsigned (*callback)(unsigned *) =
      (unsigned (*)(unsigned *))__VERIFIER_nondet_pointer();
  unsigned observed = 0, iteration = 0;
  while (__VERIFIER_nondet_uint()) {
    record(iteration == 0 ? sample(callback, &observed) : 0);
    if (state > 1) reach_error();
    ++iteration;
  }
}
#ifdef VEREDA_NATIVE
#include <stdlib.h>
void reach_error(void) { exit(1); }
static unsigned native_callback(unsigned *p) { *p = 1; return 3; }
void *__VERIFIER_nondet_pointer(void) { return (void *)native_callback; }
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned calls;
  return calls++ < 32;
}
#endif
