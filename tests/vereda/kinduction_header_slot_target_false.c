// RUN: -m32 --k-induction --max-k-step 10 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 10 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^FAILED CHECK: assertion$
// A write through the changed slot must persist across an idle iteration.
extern void reach_error(void);
unsigned a, b, *slots[2] = {&a, &a};
int main(void) {
  for (unsigned i = 0;; ++i) {
    if (i == 7 && b) reach_error();
    if (i == 1) slots[1] = &b;
    if (i == 2) *slots[1] = 1;
  }
}
