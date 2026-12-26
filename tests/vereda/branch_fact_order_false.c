// RUN: --k-induction --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// y may start one above n and stays there.
int __VERIFIER_nondet_int(void);
void reach_error(void);

int main(void) {
  int x = __VERIFIER_nondet_int(), y = __VERIFIER_nondet_int(), n = __VERIFIER_nondet_int();
  if (!(x >= 0 && x <= y && y <= n + 1 && n < 1000))
    return 0;
  while (x < n) {
    x++;
    if (x > y)
      y++;
  }
  if (y != n)
    reach_error();
}
