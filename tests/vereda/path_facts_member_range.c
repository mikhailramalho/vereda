// RUN: --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
// The allowed alternatives bound x before exclusions leave only 2.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
__attribute__((noinline)) static int same(int x, int y) { return x == y; }
__attribute__((noinline)) static int allowed(int x) {
  return same(x, 1) || same(x, 2) || same(x, 3) || same(x, 4) || same(x, 5) || same(x, 6);
}
int main(void) {
  int x = __VERIFIER_nondet_int();
  __VERIFIER_assume(allowed(x));
  __VERIFIER_assume(x != 1 && x != 3 && x != 4 && x != 5 && x != 6);
  if (x != 2)
    reach_error();
}
