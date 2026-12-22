// RUN: --incremental-bmc --max-k-step 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT-NOT: Invariant global loads exclude
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
int phase;
int main(void) {
  int old = phase;
  phase = 1;
  if (old != 1)
    reach_error();
}
