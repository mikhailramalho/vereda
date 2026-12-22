// RUN: -m32 --max-k-step 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --max-k-step 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Explicit-state search exhausted
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
__attribute__((noinline)) int __VERIFIER_assume(int value) {
  return value == 0;
}
__attribute__((noinline)) int __VERIFIER_assert(int value) {
  return value != 0;
}
int main(void) {
  while (1) {
    int input = __VERIFIER_nondet_int();
    if (input != 0) return 0;
    int a = __VERIFIER_assume(0), b = __VERIFIER_assert(0);
    if (a != 1 || b != 0) reach_error();
  }
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
