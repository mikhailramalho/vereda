// From #1774
// RUN: -m32 --property termination --max-k-step 5
// RUN: -m64 --property termination --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_TERMINATION$
extern int __VERIFIER_nondet_int(void);
// Alternating choices restore both counters.
unsigned x = 500, y = 500;
static void drain(void) {
  while (x >= 2 && y >= 2 && x < 1000 && y < 1000) {
    if (__VERIFIER_nondet_int()) { x -= 2; ++y; }
    else { x += 2; --y; }
  }
}
int main(void) {
  drain();
  return 0;
}
