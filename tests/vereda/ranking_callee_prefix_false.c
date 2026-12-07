// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^VERIFICATION (UNKNOWN|FAILED)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// f's only loop never ends for f(0); a prefix fact must hold on every call.
extern int __VERIFIER_nondet_int(void);
void f(int s) {
  int x = 100;
  while (x > 0) x -= __VERIFIER_nondet_int() ? s : 2 * s;
}
int main(void) {
  f(1);
  f(0);
  return 0;
}
