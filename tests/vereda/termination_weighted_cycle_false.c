// RUN: -m32 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --max-k-step 4 --termination --prune-const-writes
// EXPECT: VERIFICATION (UNKNOWN|FAILED)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Alternating arms returns to the same state.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint() % 11;
  unsigned y = __VERIFIER_nondet_uint() % 11;
  while (x < 200 && y < 200 && 3*x + y > 5) {
    if (__VERIFIER_nondet_uint()) { --x; y += 2; }
    else { ++x; y -= 2; }
  }
}
