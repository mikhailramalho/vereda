// RUN: -m32 --k-induction --max-k-step 4 --property unreach-call --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property unreach-call --witness -
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: "!\(
// Negative n takes the zero-trip path. A bound on i - n is conditional.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n > 1000000)
    return 0;
  int k = n, i = 0;
  while (i < n) {
    --k;
    i += 2;
  }
  int j = 0;
  while (j < n / 2) {
    if (k <= 0)
      reach_error();
    --k;
    ++j;
  }
  return 0;
}
