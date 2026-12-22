// RUN: --incremental-bmc --max-k-step 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
int phase;
int main(void) {
  int value;
  __asm__ volatile("" : "=r"(value));
  if (phase != 0)
    reach_error();
  return value;
}
