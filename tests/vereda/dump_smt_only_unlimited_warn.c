// --dump-smt-only with --unlimited-k-steps warns that it may not stop on its
// own, then runs: without a loop the walk finishes at bound 1.
// RUN: --dump-smt-only --unlimited-k-steps
// EXPECT: ^\[WARNING\] --dump-smt-only with --unlimited-k-steps dumps a formula for every bound and does not stop on its own$
// EXPECT: ^; bound 1$
// EXPECT-NOT: VERIFICATION
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  __VERIFIER_assert(__VERIFIER_nondet_int() != 7);
  return 0;
}
