// #1137: the safe twin of bounds_dead_sum_loop_fail; p stops at the end of b.
// RUN: --unwind 10
// RUN: --k-induction --max-k-step 10
// RUN: --max-k-step 10
// EXPECT: ^VERIFICATION SUCCESSFUL$
int a[1];
int b[5];

int main(void)
{
  int *p = a;
  int s = 0;
  int i;
  for (i = 0; i < 6; i++)
  {
    if (p != a)
    {
      s += *p;
      p++;
    }
    else
      p = b;
  }
  return 0;
}
