// RUN: -m32 --k-induction --max-k-step 32 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 32 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Reachable inner cut; retrying with its transition
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
static void run(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned j = 0;
    while (__VERIFIER_nondet_uint()) {
      ++j;
      if (j == 17) __VERIFIER_error();
    }
  }
}
int main(void) {
  while (__VERIFIER_nondet_uint()) run();
}
