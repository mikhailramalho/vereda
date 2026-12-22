// RUN: -m32 --k-induction --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^FAILED CHECK: assertion$
// The two slots start equal and can take the same new value. They need
// independent choices for the state between the two assignments.
extern void reach_error(void);
unsigned a, b, *p = &a, *q = &a;
int main(void) {
  for (unsigned i = 0;; ++i) {
    if (i == 3 && p != q) reach_error();
    if (i == 1) p = &b;
    if (i == 4) q = &b;
  }
}
