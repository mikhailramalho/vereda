// RUN: -m32 --property termination --max-k-step 5
// RUN: -m64 --property termination --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
extern int __VERIFIER_nondet_int(void);
// Both stored cells contribute to the decreasing sum.
unsigned x = 500, y = 500;
static void drain(void) {
  while (x >= 2 && y >= 2 && x < 1000 && y < 1000) {
    if (__VERIFIER_nondet_int()) { x -= 2; ++y; }
    else { ++x; y -= 2; }
  }
}
int main(void) {
  drain();
  return 0;
}
