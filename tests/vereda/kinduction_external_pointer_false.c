// RUN: -m64 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: k-induction with an external call in the loop: __vereda_unknown_target
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Writable pointer arguments remain refused by the step; the base must
// still find the delayed failure after the callback writes the local.
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  int (*callback)(unsigned *) = (int (*)(unsigned *))__VERIFIER_nondet_pointer();
  unsigned observed = 0, iteration = 0;
  while (__VERIFIER_nondet_uint()) {
    if (iteration == 0)
      callback(&observed);
    if (iteration == 12 && observed != 0)
      reach_error();
    ++iteration;
  }
}
#ifdef VEREDA_NATIVE
void reach_error(void) { __builtin_trap(); }
static int native_callback(unsigned *p) { *p = 1; return 37; }
void *__VERIFIER_nondet_pointer(void) { return (void *)native_callback; }
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned calls;
  return calls++ < 16;
}
#endif
