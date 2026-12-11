// RUN: -m64 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The arbitrary header must include writes retained from an earlier call.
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
