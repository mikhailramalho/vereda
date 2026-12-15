// --incremental-bmc stops at the first bound whose unwinding assertions
// hold: the four-round loop fits before the next bound at bound 4.
// RUN: --incremental-bmc
// EXPECT: ^\[INFO\] Bound 2 too small: unwinding assertion loop 0 function main line [0-9]+$
// EXPECT-NOT: ^\[INFO\] Bound 4 too small
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  int s = 0;
  // u * u != 2 always holds, but the walker cannot fold it: the loop's
  // iterations keep an open check, so only the finite window can extend it.
  unsigned u = __VERIFIER_nondet_uint();
  for (int i = 0; i < 4; ++i) {
    __VERIFIER_assert(u * u != 2);
    s += i;
  }
  __VERIFIER_assert(s == 6);
  return 0;
}
