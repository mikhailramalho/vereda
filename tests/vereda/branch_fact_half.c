// RUN: --k-induction --incremental-bmc --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// 2 * n is i when i is even and i + 1 when it is odd, and i <= 2 * k unless
// k is negative.
int __VERIFIER_nondet_int(void);
void reach_error(void);

int main(void) {
  int n = 0, k = __VERIFIER_nondet_int();
  if (k > 1000000 || k < -1000000)
    return 0;
  for (int i = 0; i < 2 * k; i++)
    if (i % 2 == 0)
      n++;
  if (k >= 0 && n != k)
    reach_error();
}
