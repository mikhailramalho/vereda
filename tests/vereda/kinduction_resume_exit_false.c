// RUN: -m32 --k-induction --k-step 1 --max-k-step 10
// RUN: -m64 --k-induction --k-step 1 --max-k-step 10
// RUN: -m64 --k-induction --k-step 2 --max-k-step 10
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Resuming inductive step
// The violation is only on the exit path after five iterations; the
// checked iteration's exit check must not survive as an assumption.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint())
    x = x < 9 ? x + 1 : 9;
  __VERIFIER_assert(x != 5);
  return 0;
}
