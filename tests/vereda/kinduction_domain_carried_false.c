// RUN: -m32 --property unreach-call --k-induction --max-k-step 513
// RUN: -m64 --property unreach-call --k-induction --max-k-step 513
// EXPECT: ^VERIFICATION FAILED$
// Using one snapshot for all reads would make the last row contain ones.
// Each row actually depends on the preceding store, so replay is required.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned a[33][512] = {0};
  for (int i = 1; i < 33; ++i)
    for (int j = 0; j < 512; ++j)
      a[i][j] = a[i - 1][j] + 1;
  int seen = 0;
  while (__VERIFIER_nondet_uint()) {
    if (seen && a[32][11] != 1)
      reach_error();
    seen = 1;
  }
}
