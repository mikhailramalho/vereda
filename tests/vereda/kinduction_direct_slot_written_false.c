// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// RUN: -m32 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
extern void reach_error(void);
int values[8];
int other[8];
int *base = values;
void initialise(void) { base = values; }
int main(void) {
  initialise();
  unsigned iteration = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned index = __VERIFIER_nondet_uint();
    __VERIFIER_assume(index < 8);
    // Moving the slot makes the later assertion fail without invalid access.
    base[index] = 1;
    if (iteration == 100) base = other;
    if (base[index] != 1) reach_error();
    __VERIFIER_assert(base[index] == 1);
    ++iteration;
  }
}
