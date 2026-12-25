// RUN: -m32 --property unreach-call --k-induction --max-k-step 513
// RUN: -m64 --property unreach-call --k-induction --max-k-step 513
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A second nest reads a masked input and adds its column number.
// Check both the value and its correlation at a symbolic position.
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
  unsigned row = __VERIFIER_nondet_uint() % 32;
  unsigned col = __VERIFIER_nondet_uint() % 512;
  int seen = 0;
  while (__VERIFIER_nondet_uint()) {
    if (seen && (b[row][col] != a[row][col] + col || b[row][col] > col + 15))
      reach_error();
    seen = 1;
  }
}
