// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN:
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT: Inductive step k = 3 inconclusive
// EXPECT-NOT: Inductive step unavailable
// The lowered unknown-target call may change observed and retain its address.
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  void (*callback)(unsigned *) =
      (void (*)(unsigned *))__VERIFIER_nondet_pointer();
  unsigned observed = 0, state = 0, iteration = 0;
  while (__VERIFIER_nondet_uint()) {
    if (iteration == 0) callback(&observed);
    if (iteration == 12 && observed != 0) reach_error();
    state = state == 0 ? 1 : 0;
    ++iteration;
  }
}
#ifdef VEREDA_NATIVE
void reach_error(void) { __builtin_trap(); }
static void native_callback(unsigned *p) { *p = 1; }
void *__VERIFIER_nondet_pointer(void) { return (void *)native_callback; }
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned calls;
  return calls++ < 16;
}
#endif
