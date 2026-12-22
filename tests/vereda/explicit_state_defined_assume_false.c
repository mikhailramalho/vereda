// RUN: -m32 --max-k-step 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --max-k-step 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Explicit-state search exhausted
extern int __VERIFIER_nondet_int(void);
extern _Bool __VERIFIER_nondet_bool(void);
extern void reach_error(void);
__attribute__((noinline)) void __VERIFIER_assume(int value) {
  if (__VERIFIER_nondet_bool()) return;
}
int main(void) {
  while (1) {
    int input = __VERIFIER_nondet_int();
    if (input != 0) return 0;
    __VERIFIER_assume(0);
    reach_error();
  }
}
