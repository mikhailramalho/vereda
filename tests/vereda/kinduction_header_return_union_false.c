// RUN: -m32 --k-induction --max-k-step 10 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 10 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^FAILED CHECK: assertion$
// Ignoring one of the helper's return values would leave b untouched
// in the header before the check. The write occurs several visits earlier.
extern void reach_error(void);
unsigned a, b;
__attribute__((noinline)) unsigned *pick(unsigned n, unsigned *second) {
  if (n == 2) return second;
  return &a;
}
int main(void) {
  for (unsigned i = 0;; ++i) {
    if (i == 7 && b) reach_error();
    *pick(i, &b) = 1;
  }
}
