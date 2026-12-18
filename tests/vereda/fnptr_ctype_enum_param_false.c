// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// An enum parameter is compatible with the enum's integer type (C17 6.7.2.2p4).
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
enum e { A, B };
static void f(enum e x) {
  if (x == B && 1)
    reach_error();
}
void (*hook)(enum e) = f;

int main(void) {
  hook(A); // keeps f address-taken
  void (*p)(unsigned) = (void (*)(unsigned))__VERIFIER_nondet_pointer();
  p(1);
}

#ifdef VEREDA_NATIVE
void *__VERIFIER_nondet_pointer(void) { return (void *)f; }
void reach_error(void) { __builtin_trap(); }
#endif
