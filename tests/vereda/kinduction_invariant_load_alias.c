// RUN: --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: --incremental-bmc --max-k-step 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT-NOT: Invariant global loads exclude
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
int value = 4;
void change(int *out) { *out = 5; }
int main(void) {
  change(&value);
  if (value != 4)
    reach_error();
}
