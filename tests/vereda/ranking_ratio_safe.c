// RUN: -m32 --property termination --max-k-step 5
// RUN: -m64 --property termination --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
extern int __VERIFIER_nondet_int(void);
// The two arms require 3/2 < p/q < 5/3 for p*x + q*y.
int main(void) {
  unsigned x = 500, y = 500;
  while (x >= 2 && y >= 5 && x < 1000 && y < 1000) {
    if (__VERIFIER_nondet_int()) { x -= 2; y += 3; }
    else { x += 3; y -= 5; }
  }
  return 0;
}
