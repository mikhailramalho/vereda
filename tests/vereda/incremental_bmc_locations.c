// Both functions have a loop 0; increasing bounds must identify each one.
// RUN: --incremental-bmc --max-k-step 5
// EXPECT: ^\[INFO\] Bound 1 too small: unwinding assertion loop 0 \[first.assertion.2\] file .*incremental_bmc_locations.c line 11 column 3 function first$
// EXPECT: ^\[INFO\] Bound 3 too small: unwinding assertion loop 0 \[second.assertion.1\] file .*incremental_bmc_locations.c line 17 column 3 function second$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);

int first(void) {
  int s = 0;
  __VERIFIER_assert(s == 0);
  for (int i = 0; i < 2; ++i)
    s += i;
  return s;
}
int second(void) {
  int s = 0;
  for (int i = 0; i < 4; ++i)
    s += i;
  return s;
}
int main(void) {
  __VERIFIER_assert(first() == 1);
  __VERIFIER_assert(second() == 6);
  return 0;
}
