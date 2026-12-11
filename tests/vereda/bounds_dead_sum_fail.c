// #1137: straight-line code. The value read from b[i] feeds only a sum that
// nothing uses, which a later pass removes with the read; b[5] is past the
// end of b.
// RUN: --unwind 10
// RUN: --k-induction --max-k-step 10
// RUN: --max-k-step 10
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\s+FAILED\s+\[main\.array-bounds-violated\.1\]\s+line 20\s+dereference failure: array bounds violated$
int __VERIFIER_nondet_int(void);
int b[5];

int main(void)
{
  int i = __VERIFIER_nondet_int();
  int s = 0;
  if (i < 0 || i > 5)
    return 0;
  if (i > 2)
    s = 1;
  s += b[i] * 2;
  return 0;
}
