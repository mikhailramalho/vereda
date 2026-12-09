// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// f's prefix guard s >= 1 holds on every call, so it ranks f's only loop.
extern int __VERIFIER_nondet_int(void);
void f(int s) {
  if (s < 1 || s > 100) return;
  int x = __VERIFIER_nondet_int();
  while (x > 0) x -= __VERIFIER_nondet_int() ? s : 1;
}
int main(void) {
  f(__VERIFIER_nondet_int());
  f(__VERIFIER_nondet_int());
  return 0;
}
