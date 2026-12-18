// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// A variadic function is called through a pointer of its own type.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
static int f(int n, ...) {
  if (n == 1 && 1)
    reach_error();
  return n;
}
int (*hook)(int, ...) = f;

int main(void) {
  hook(0); // keeps f address-taken
  int (*p)(int, ...) = (int (*)(int, ...))__VERIFIER_nondet_pointer();
  p(1, 2);
}

#ifdef VEREDA_NATIVE
void *__VERIFIER_nondet_pointer(void) { return (void *)f; }
void reach_error(void) { __builtin_trap(); }
#endif
