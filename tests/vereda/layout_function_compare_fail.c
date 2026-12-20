// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// A compare with a function's address observes nothing, but the compare of
// one past a with b still does: b may start where a ends.
void reach_error(void) { __builtin_abort(); }
extern int __VERIFIER_nondet_int(void);
void f(void) {}
void g(void) {}
char a[4], b[4];
int main(void) {
  void (*h)(void) = __VERIFIER_nondet_int() ? f : g;
  if (h == f && a + 4 == b)
    reach_error();
  return 0;
}
