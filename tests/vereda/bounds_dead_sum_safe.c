// #1137: the safe twin of bounds_dead_sum_fail; i stays inside b.
// RUN: --unwind 10
// RUN: --k-induction --max-k-step 10
// RUN: --max-k-step 10
// EXPECT: ^VERIFICATION SUCCESSFUL$
int __VERIFIER_nondet_int(void);
int b[5];

int main(void)
{
  int i = __VERIFIER_nondet_int();
  int s = 0;
  if (i < 0 || i > 4)
    return 0;
  if (i > 2)
    s = 1;
  s += b[i] * 2;
  return 0;
}
