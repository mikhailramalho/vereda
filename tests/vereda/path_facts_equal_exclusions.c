// RUN: --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
// Equal values retain exclusions learned on either side before equality.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
  int y = __VERIFIER_nondet_int();
  __VERIFIER_assume(x != 5);
  __VERIFIER_assume(y != 6);
  __VERIFIER_assume(x == y);
  if (y == 5 || x == 6)
    reach_error();
}
