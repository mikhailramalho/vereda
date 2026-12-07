// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
int main(void) {
  long x = __VERIFIER_nondet_int();
  long step = __VERIFIER_nondet_int() ? 0 : 2;
  while (x > 0) x -= step;
  return 0;
}
