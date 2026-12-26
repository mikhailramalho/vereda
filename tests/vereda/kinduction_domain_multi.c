// RUN: -m32 --property unreach-call --k-induction --max-k-step 513
// RUN: -m64 --property unreach-call --k-induction --max-k-step 513
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Two streams share a footprint but each has its own store guard.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  static unsigned a[32][517], b[32][517];
  a[7][514] = 3;
  b[7][514] = 4;
  a[7][11] = 5;
  b[7][12] = 6;
  for (int i = 0; i < 32; ++i)
    for (int j = 0; j < 512; ++j) {
      unsigned x = __VERIFIER_nondet_uint() & 31;
      if (j != 11) a[i][j] = x;
      if (j != 12) b[i][j] = x + 1;
    }
  while (__VERIFIER_nondet_uint())
    if (a[7][514] != 3 || b[7][514] != 4 || a[7][11] != 5 ||
        b[7][12] != 6 || a[31][511] + 1 != b[31][511] ||
        a[31][512] != 0 || b[31][512] != 0)
      reach_error();
}
