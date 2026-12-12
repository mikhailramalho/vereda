// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN:
// EXPECT: a loop transition storing possible pointer provenance with an external call
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Scalar nondeterminism passes through two callees before a store.
// The conditional callback's retained effects must already exist at the header.
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned long state;
static __attribute__((noinline)) void record(unsigned long value) { state = value; }
static __attribute__((noinline)) void forward(unsigned long value) { record(value); }
int main(void) {
  void (*callback)(unsigned *) =
      (void (*)(unsigned *))__VERIFIER_nondet_pointer();
  unsigned observed = 0, iteration = 0, flag = 0;
  while (__VERIFIER_nondet_uint()) {
    forward(__VERIFIER_nondet_uint() & 1);
    if (iteration == 0) callback(&observed);
    forward((unsigned long)&observed);
    if (flag > 1) reach_error();
    flag = flag == 0 ? 1 : 0;
    ++iteration;
  }
}
#ifdef VEREDA_NATIVE
#include <stdlib.h>
void reach_error(void) { exit(1); }
static void native_callback(unsigned *p) { *p = 1; }
void *__VERIFIER_nondet_pointer(void) { return (void *)native_callback; }
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned calls;
  return calls++ < 32;
}
#endif
