// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A long preceding loop must not hide this violation from the proof.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned i = 0;
  while (i < 200)
    i += __VERIFIER_nondet_uint() & 1;
  unsigned j = 0;
  while (j < 200) {
    __VERIFIER_assert(i != 200 || j != 0);
    j += __VERIFIER_nondet_uint() & 1;
  }
}
