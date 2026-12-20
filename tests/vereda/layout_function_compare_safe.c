// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Code and data addresses never meet: one past a, or any pointer into the
// data, never equals the address of f, so the compares observe neither a
// nor f.
void reach_error(void) { __builtin_abort(); }
extern int __VERIFIER_nondet_int(void);
void f(void) {}
void g(void) {}
char a[4];
int main(void) {
  void (*h)(void) = __VERIFIER_nondet_int() ? f : g;
  if ((void *)(a + 4) == (void *)f || (void *)a == (void *)h)
    reach_error();
  return 0;
}
