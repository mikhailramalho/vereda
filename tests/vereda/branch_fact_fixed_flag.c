// RUN: --k-induction --incremental-bmc --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// a == b only if a flag set before the loop holds; the loop never reads it.
int __VERIFIER_nondet_int(void);
void reach_error(void);

int main(void) {
  unsigned a = 0, b = 0, j = 1, i;
  int flag = __VERIFIER_nondet_int();
  i = flag ? 0 : 1;
  while (__VERIFIER_nondet_int()) {
    a++;
    b += j - i;
    i += 2;
    if (i % 2 == 0)
      j += 2;
    else
      j++;
  }
  if (flag && a != b)
    reach_error();
}
