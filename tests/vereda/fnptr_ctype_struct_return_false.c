// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// A function returning a struct is called through a pointer of its own type.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
struct pair { int a, b; };
static struct pair f(int x) {
  if (x == 1 && 1)
    reach_error();
  struct pair r = {x, x};
  return r;
}
struct pair (*hook)(int) = f;

int main(void) {
  hook(0); // keeps f address-taken
  struct pair (*p)(int) = (struct pair (*)(int))__VERIFIER_nondet_pointer();
  p(1);
}

#ifdef VEREDA_NATIVE
void *__VERIFIER_nondet_pointer(void) { return (void *)f; }
void reach_error(void) { __builtin_trap(); }
#endif
