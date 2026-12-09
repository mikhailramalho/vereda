// RUN: -m32 --k-induction --max-k-step 4 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 4 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Reachable inner cut; retrying with its transition
// EXPECT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
static void run(unsigned value) {
  while (__VERIFIER_nondet_uint()) {
    while (__VERIFIER_nondet_uint()) {
      if (value > 3) __VERIFIER_error();
    }
  }
}
int main(void) {
  unsigned outer = 0;
  while (__VERIFIER_nondet_uint()) {
    run(outer);
    outer = (outer + 1) % 4;
  }
}
