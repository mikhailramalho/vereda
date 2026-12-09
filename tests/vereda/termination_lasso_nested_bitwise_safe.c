// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^(TRUE|UNKNOWN)$
// EXPECT-NOT: ^FALSE_TERMINATION$
// Uses only operations admitted by #1037. Equal inner phis across
// activations omit y, which is an outer-loop live-in to the inner guard.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  if (x != 3 || y != 2) return 0;
  while (y) {
    while (x > y) x ^= 2u;
    y = y == 2 ? 1 : 0;
  }
  return 0;
}
