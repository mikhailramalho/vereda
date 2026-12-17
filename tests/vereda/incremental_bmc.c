// --incremental-bmc stops at the first bound whose unwinding assertions
// hold. The exact four-round loop fits in the shared budget at bound 1.
// RUN: --incremental-bmc
// EXPECT: Checking bound k = 1$
// EXPECT-NOT: too small
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  int s = 0;
  // u * u != 2 always holds, but the walker cannot fold it: the loop's
  // iterations keep an open check throughout the extra rounds.
  unsigned u = __VERIFIER_nondet_uint();
  for (int i = 0; i < 4; ++i) {
    __VERIFIER_assert(u * u != 2);
    s += i;
  }
  __VERIFIER_assert(s == 6);
  return 0;
}
