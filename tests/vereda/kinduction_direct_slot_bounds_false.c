// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int values[8];
int *base = values;
void initialise(void) { base = values; }
int main(void) {
  initialise();
  unsigned iteration = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned index = __VERIFIER_nondet_uint();
    __VERIFIER_assume(index < 8);
    // The first invalid store is in iteration 101.
    if (iteration == 100) index = 8;
    base[index] = 1;
    __VERIFIER_assert(base[index] == 1);
    ++iteration;
  }
}
