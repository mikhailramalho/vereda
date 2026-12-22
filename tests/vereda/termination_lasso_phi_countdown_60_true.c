// RUN: --incremental-bmc --max-k-step 500 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// The decrement reaches the latch through a phi; no header state repeats.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = __VERIFIER_nondet_int(), y = 0;
  if (x < 0 || x > 60) return 0;
  while (x > 0) {
    if (y > 5) { y = 0; x = x - 1; }
    else y = y + 1;
  }
  return 0;
}
