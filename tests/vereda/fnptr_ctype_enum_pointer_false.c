// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// An integer parameter can be called through a pointer taking the compatible enum.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
enum e { A, B };
static void f(unsigned x) {
  if (x == 1 && 1)
    reach_error();
}
void (*hook)(unsigned) = f;

int main(void) {
  hook(0); // keeps f address-taken
  void (*p)(enum e) = (void (*)(enum e))__VERIFIER_nondet_pointer();
  p(B);
}

#ifdef VEREDA_NATIVE
void *__VERIFIER_nondet_pointer(void) { return (void *)f; }
void reach_error(void) { __builtin_trap(); }
#endif
