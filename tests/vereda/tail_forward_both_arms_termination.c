// RUN: -m64 --property-file %S/properties/termination.prp
// RUN: -m32 --property-file %S/properties/termination.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// tail_forward_both_arms.c under the termination property (#1485).
extern unsigned __VERIFIER_nondet_uint(void);
unsigned f(unsigned n) {
  unsigned r;
  if (n == 0) r = 0;
  else if (n == 25) r = f(n - 2);
  else r = f(n - 1);
  return r;
}
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 60) return 0;
  f(n);
  return 0;
}
