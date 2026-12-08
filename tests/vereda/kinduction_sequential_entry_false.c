// RUN: --entry foo --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Two sequential loops in an entry function other than main.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int foo(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int())
    ++i;
  int s = 0;
  while (__VERIFIER_nondet_int())
    ++s;
  __VERIFIER_assert(s != 3);
  return (int)i;
}
