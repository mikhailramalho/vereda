// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The nondeterministic index keeps the pointer checks in the prepared IR.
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
    __VERIFIER_assert(base[index] == 0);
    ++iteration;
  }
}
