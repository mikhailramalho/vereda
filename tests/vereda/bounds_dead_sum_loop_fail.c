// #1137: s is never used, so the read *p loses its last use only when a
// later pass removes the dead sum; its bounds check must stay. p walks off
// b on the seventh iteration.
// RUN: --unwind 10
// RUN: --k-induction --max-k-step 10
// RUN: --max-k-step 10
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\s+FAILED\s+\[main\.array-bounds-violated\.1\]\s+line 21\s+dereference failure: array bounds violated$
int a[1];
int b[5];

int main(void)
{
  int *p = a;
  int s = 0;
  int i;
  for (i = 0; i < 8; i++)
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
