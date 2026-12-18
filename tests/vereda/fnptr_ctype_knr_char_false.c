// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// A definition without a prototype taking a char is called as one taking an int (C17 6.7.6.3p15).
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
static void f(c) char c;
{
  if (c == 1 && 1)
    reach_error();
}
void (*hook)(int) = f;

int main(void) {
  hook(0); // keeps f address-taken
  void (*p)(int) = (void (*)(int))__VERIFIER_nondet_pointer();
  p(1);
}

#ifdef VEREDA_NATIVE
void *__VERIFIER_nondet_pointer(void) { return (void *)f; }
void reach_error(void) { __builtin_trap(); }
#endif
