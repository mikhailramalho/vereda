// RUN: -m32 --property unreach-call --k-induction --max-k-step 513
// RUN: -m64 --property unreach-call --k-induction --max-k-step 513
// EXPECT: ^VERIFICATION FAILED$
// The first base case misses this bug. Reusing one input for a whole
// column would let induction prove the assertion before the next base.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int main(void) {
  int a[50][512];
  for (int i = 0; i < 50; ++i)
    for (int j = 0; j < 512; ++j)
      a[i][j] = __VERIFIER_nondet_int();
  int seen = 0;
  while (__VERIFIER_nondet_int()) {
    if (seen && a[0][511] != a[49][511])
      reach_error();
    seen = 1;
  }
}
