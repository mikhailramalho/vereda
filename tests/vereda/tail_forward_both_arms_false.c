// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// tail_forward_both_arms.c with a wrong result twenty calls deep.
extern void __assert_fail(const char *, const char *, unsigned int, const char *);
void reach_error() { __assert_fail("0", "t.c", 3, "reach_error"); }
extern unsigned __VERIFIER_nondet_uint(void);
unsigned f(unsigned n) {
  unsigned r;
  if (n == 0) r = 0;
  else if (n == 40) r = 1;
  else if (n & 1) r = f(n - 1);
  else r = f(n - 1);
  return r;
}
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n < 60 || n > 63) return 0;
  if (f(n) != 0) reach_error();
  return 0;
}
