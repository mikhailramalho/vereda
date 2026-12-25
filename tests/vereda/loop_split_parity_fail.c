// The two ways alternate, but for iteration 30, where a pair not seen before occurs.
// RUN: --k-induction --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
extern void abort(void);
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static void check(int ok) {
  if (!ok) {
    reach_error();
    abort();
  }
}

int main(void) {
  int n = 0, k = __VERIFIER_nondet_int();
  if (k < 0 || k > 1000000)
    return 0;
  for (int i = 0; i < 2 * k; i++)
    if (i % 2 == 0 && i != 30)
      n++;
  check(n == k);
}
