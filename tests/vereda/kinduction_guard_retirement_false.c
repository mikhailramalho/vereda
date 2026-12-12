// RUN: -m32 --k-induction --max-k-step 12
// RUN: -m64 --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The second loop always runs twice, so the base case finishes it early, but
// what reaches it depends on the first loop, which is not finished yet: the
// second loop's step must stay until the first one retires.
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint() && x < 100)
    ++x;
  for (unsigned j = 0; j < 2; ++j)
    if (x == 7) __VERIFIER_error();
}
