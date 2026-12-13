// RUN: -m32 --k-induction --max-k-step 2 --no-summarize-array-loops --explicit-state-search=false
// RUN: -m64 --k-induction --max-k-step 2 --no-summarize-array-loops --explicit-state-search=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT: Reachable inner cut; retrying with its transition
// EXPECT-NOT: Inductive step unavailable
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  while (__VERIFIER_nondet_uint())
    while (__VERIFIER_nondet_uint())
      __VERIFIER_assert(1);
}
