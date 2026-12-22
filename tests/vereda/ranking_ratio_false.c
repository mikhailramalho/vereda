// From #1774
// RUN: -m32 --max-k-step 5 --termination --prune-const-writes
// RUN: -m64 --max-k-step 5 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: non-termination$
extern int __VERIFIER_nondet_int(void);
// Alternating choices restore both counters.
int main(void) {
  unsigned x = 500, y = 500;
  while (x >= 2 && y >= 5 && x < 1000 && y < 1000) {
    if (__VERIFIER_nondet_int()) { x -= 2; y += 3; }
    else { x += 2; y -= 3; }
  }
  return 0;
}
