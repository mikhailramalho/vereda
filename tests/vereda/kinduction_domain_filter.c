// RUN: -m32 --property unreach-call --k-induction --max-k-step 513
// RUN: -m64 --property unreach-call --k-induction --max-k-step 513
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A completed nest satisfies the assumption at every written cell.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

int main(void) {
  unsigned a[32][512];
  for (int i = 0; i < 32; ++i)
    for (int j = 0; j < 512; ++j) {
      unsigned x = __VERIFIER_nondet_uint();
      __VERIFIER_assume(x < 8);
      a[i][j] = x;
    }
  int seen = 0;
  while (__VERIFIER_nondet_uint()) {
    if (seen && (a[17][33] > 7))
      reach_error();
    seen = 1;
  }
}
