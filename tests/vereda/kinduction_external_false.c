// RUN: -m64 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Solving inductive step k = 1
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A pointer-free external call can still change declared external memory.
// Call only in the first iteration and delay the check: omitting the
// external header havoc could hide the base counterexample.
extern unsigned observed;
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  int (*callback)(void) = (int (*)(void))__VERIFIER_nondet_pointer();
  unsigned iteration = 0;
  observed = 0;
  while (__VERIFIER_nondet_uint()) {
    if (iteration == 0)
      callback();
    if (iteration == 12 && observed != 0)
      reach_error();
    ++iteration;
  }
}
#ifdef VEREDA_NATIVE
void reach_error(void) { __builtin_trap(); }
unsigned observed;
static int native_callback(void) { observed = 1; return 37; }
void *__VERIFIER_nondet_pointer(void) { return (void *)native_callback; }
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned calls;
  return calls++ < 16;
}
#endif
