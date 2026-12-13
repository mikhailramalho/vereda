// RUN: -m32 --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 8 --no-summarize-array-loops
// Keep #1157 on checked unrolling of the variable-bound inner loop.
// Test parity on a parameter so the caller has no direct global remainder
// or mask from which to propose a residue at its header.
// EXPECT: Inconclusive inner transition; retrying with header candidates
// EXPECT-NOT: Loop invariant candidate .*urem
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 5
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned value;
static unsigned parity(unsigned x) { return x % 2; }
static void inner(unsigned n) {
  for (unsigned j = 0; j < n; j += __VERIFIER_nondet_uint() ? 1 : 2) {
    value += __VERIFIER_nondet_uint() ? 2 : 4; // not a constant step, so no parity candidate
  }
}
int main(void) {
  unsigned outer = 0;
  while (__VERIFIER_nondet_uint() && outer < 5) {
    inner(outer);
    if (parity(value) != 0) __VERIFIER_error();
    outer = (outer + __VERIFIER_nondet_uint()) % 5;
  }
}
