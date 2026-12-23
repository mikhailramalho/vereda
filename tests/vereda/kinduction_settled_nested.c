// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7
// EXPECT: Proved by base case \(complete unwinding\)
// EXPECT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
static volatile unsigned sum;
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 6) return 0;
  int a[n];
  for (int row = 1; row <= n / 6; ++row)
    for (int col = 6; col > 0; --col)
      a[row * 6 - col] = col > 2 ? row : 1;
  for (int j = 0; j < n; ++j)
    sum += (unsigned)a[j];
}
