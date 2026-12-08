// RUN: --k-induction --max-k-step 5
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// The second loop's step needs the candidate s in [0,3) at its header.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int())
    ++i;
  int s = 0;
  while (__VERIFIER_nondet_int()) {
    if (s == 0)
      s = 1;
    else if (s == 1)
      s = 2;
  }
  __VERIFIER_assert(s != 3);
  return (int)i;
}
