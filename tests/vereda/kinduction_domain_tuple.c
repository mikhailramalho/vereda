// RUN: -m32 --property unreach-call --k-induction --max-k-step 513
// RUN: -m64 --property unreach-call --k-induction --max-k-step 513
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Reconstruct all four coordinates of one visit from the flattened index.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned a[2][4][8][512];
  for (int g = 0; g < 2; ++g)
    for (int h = 0; h < 4; ++h)
      for (int i = 0; i < 8; ++i)
        for (int j = 0; j < 512; ++j)
          a[g][h][i][j] =
              (g * 10 + h * 17 + i + j) ^ (__VERIFIER_nondet_uint() & 1);
  int seen = 0;
  while (__VERIFIER_nondet_uint()) {
    if (seen && ((a[1][3][4][31] & ~1u) != 96))
      reach_error();
    seen = 1;
  }
}
