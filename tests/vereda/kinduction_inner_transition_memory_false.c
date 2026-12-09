// RUN: -m32 --k-induction --max-k-step 32 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 32 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Reachable inner cut; retrying with its transition
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
unsigned value;
int main(void) {
  unsigned outer = 0;
  while (__VERIFIER_nondet_uint()) {
    value = 0;
    unsigned j = 0;
    while (j < 17) {
      value = 17;
      ++j;
    }
    if (outer == 0 && value == 17) __VERIFIER_error();
    outer = 1;
  }
}
