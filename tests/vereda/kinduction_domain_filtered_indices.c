// RUN: -m32 --property unreach-call --k-induction --max-k-step 3
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A replacement for a rejected input may itself depend on both indices.
// Exact replay also preserves the cells with no filter.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

int main(void) {
  static int a[4][8];
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 8; ++j) {
      int x = __VERIFIER_nondet_int();
      if (j % 2)
        __VERIFIER_assume(x >= i + j);
      a[i][j] = x;
    }
  while (__VERIFIER_nondet_int())
    if (a[3][5] < 8)
      reach_error();
}
