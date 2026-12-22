// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: non-termination$
// Alternating the two branches returns to the starting state.
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned long x = 500000, y = 500000;
  while (x >= 2 && y >= 2 && x < 1000000 && y < 1000000) {
    if (__VERIFIER_nondet_int()) { x -= 1; y++; }
    else { x++; y -= 1; }
  }
  return 0;
}
