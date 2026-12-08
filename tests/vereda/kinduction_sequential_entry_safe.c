// RUN: --entry foo --k-induction --max-k-step 5
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Two sequential loops in an entry function other than main.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int foo(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int())
    ++i;
  int s = 0;
  while (__VERIFIER_nondet_int())
    s = s == 0;
  __VERIFIER_assert(s != 3);
  return (int)i;
}
