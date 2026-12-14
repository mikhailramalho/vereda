// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Excluding wrap cannot preserve a residue when the step changes it.
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned old = x;
    x += 4u;
    if (x < old)
      return 0;
  }
  __VERIFIER_assert(x % 3u == 0);
  return 0;
}
