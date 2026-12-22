// From #1774
// RUN: -m32 --max-k-step 5 --termination --prune-const-writes
// RUN: -m64 --max-k-step 5 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: non-termination$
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
