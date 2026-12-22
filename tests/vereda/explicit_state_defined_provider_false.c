// RUN: -m32 --max-k-step 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --max-k-step 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Explicit-state search exhausted
extern _Bool __VERIFIER_nondet_bool(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
__attribute__((noinline)) int __VERIFIER_nondet_int(void) {
  if (__VERIFIER_nondet_bool()) reach_error();
  return (int)__VERIFIER_nondet_uint();
}
int main(void) {
  while (1) {
    int input = __VERIFIER_nondet_int();
    if (input != 0) return 0;
  }
}
