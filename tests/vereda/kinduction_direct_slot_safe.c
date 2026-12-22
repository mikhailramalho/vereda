// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// RUN: -m32 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// IR preparation can fold the slot to its initializer in this direct case.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int values[8];
int *base = values;
int main(void) {
  unsigned iteration = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned index = __VERIFIER_nondet_uint();
    __VERIFIER_assume(index < 8);
    base[index] = 1;
    __VERIFIER_assert(base[index] == 1);
    ++iteration;
  }
}
