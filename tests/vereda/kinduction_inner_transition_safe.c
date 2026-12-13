// RUN: -m32 --k-induction --max-k-step 4 --no-summarize-array-loops --explicit-state-search=false
// RUN: -m64 --k-induction --max-k-step 4 --no-summarize-array-loops --explicit-state-search=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Reachable inner cut; retrying with its transition
// EXPECT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
int main(void) {
  unsigned outer = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned j = 0;
    while (__VERIFIER_nondet_uint()) {
      ++j;
      if (outer > 3) __VERIFIER_error();
    }
    outer = (outer + 1) % 4;
  }
}
