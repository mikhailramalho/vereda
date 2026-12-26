// RUN: -m32 --property unreach-call --k-induction --max-k-step 513
// RUN: -m64 --property unreach-call --k-induction --max-k-step 513
// EXPECT: ^VERIFICATION FAILED$
// Different rows receive independent inputs, even at the same column.
// The first base cannot see the mismatch.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned a[32][512];
  for (int i = 0; i < 32; ++i)
    for (int j = 0; j < 512; ++j)
      a[i][j] = __VERIFIER_nondet_uint() & 15;
  unsigned b[32][512];
  for (int i = 0; i < 32; ++i)
    for (int j = 0; j < 512; ++j)
      b[i][j] = a[i][j] + j;
  int seen = 0;
  while (__VERIFIER_nondet_uint()) {
    if (seen && (b[17][33] != a[16][33] + 33))
      reach_error();
    seen = 1;
  }
}
