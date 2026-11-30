// RUN: --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
// Both disjuncts bound x, while their bounds on y have a full hull.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
__attribute__((noinline)) static int allowed(int x, int y) {
  return (x < 5 && y < 3) || (x < 8 && y > 9);
}
int main(void) {
  int x = __VERIFIER_nondet_int();
  int y = __VERIFIER_nondet_int();
  __VERIFIER_assume(allowed(x, y));
  if (x >= 8)
    reach_error();
}
