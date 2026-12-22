// RUN: -m32 --k-induction --max-k-step 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m32 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void) __attribute__((noreturn));
_Noreturn void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    if (x % 2) reach_error();
    x += 2;
  }
}
