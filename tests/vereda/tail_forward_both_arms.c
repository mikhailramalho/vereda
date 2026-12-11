// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction
// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// Both arms recurse, so giving each call its own return leaves the inner join
// without predecessors; its PHI still used the call TailCallElim erases (#1485).
extern void __assert_fail(const char *, const char *, unsigned int, const char *);
void reach_error() { __assert_fail("0", "t.c", 3, "reach_error"); }
extern unsigned __VERIFIER_nondet_uint(void);
unsigned f(unsigned n) {
  unsigned r;
  if (n == 0) r = 0;
  else if (n & 1) r = f(n - 1);
  else r = f(n - 1);
  return r;
}
int main(void) {
  if (f(__VERIFIER_nondet_uint() % 64) != 0) reach_error();
  return 0;
}
