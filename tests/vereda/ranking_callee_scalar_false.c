// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^VERIFICATION (UNKNOWN|FAILED)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// g's second loop is ranked from any header state; g(0) never ends.
extern int __VERIFIER_nondet_int(void);
void g(int s) {
  for (int i = 0; i < 3; ++i) {}
  int x = 100;
  while (x > 0) x -= __VERIFIER_nondet_int() ? s : 2 * s;
}
int main(void) {
  g(1);
  g(0);
  return 0;
}
