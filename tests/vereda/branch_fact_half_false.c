// RUN: --k-induction --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// The bound is odd, so the last even i counts once more.
int __VERIFIER_nondet_int(void);
void reach_error(void);

int main(void) {
  int n = 0, k = __VERIFIER_nondet_int();
  if (k > 1000000 || k < -1000000)
    return 0;
  for (int i = 0; i < 2 * k + 1; i++)
    if (i % 2 == 0)
      n++;
  if (k > 3 && n != k)
    reach_error();
}
