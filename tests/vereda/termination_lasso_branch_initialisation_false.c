// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Both paths initialise the local in this lifetime. Neither store alone
// dominates the read. Choosing zero on each call keeps the loop running.
extern int __VERIFIER_nondet_int(void);
static int stop(void) {
  int result;
  if (__VERIFIER_nondet_int())
    result = 1;
  else
    result = 0;
  return result;
}
int main(void) {
  while (!stop()) {
  }
}
