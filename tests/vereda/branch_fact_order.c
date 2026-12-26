// RUN: --k-induction --incremental-bmc --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Needs x <= y and y <= n, which the program tests only as x + 1 > y and
// y == n.
int __VERIFIER_nondet_int(void);
void reach_error(void);

int main(void) {
  int x = __VERIFIER_nondet_int(), y = __VERIFIER_nondet_int(), n = __VERIFIER_nondet_int();
  if (!(x >= 0 && x <= y && y < n))
    return 0;
  while (x < n) {
    x++;
    if (x > y)
      y++;
  }
  if (y != n)
    reach_error();
}
