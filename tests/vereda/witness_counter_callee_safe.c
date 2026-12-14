// RUN: -m32 --k-induction --max-k-step 8 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 8 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate @value urem 2 in \[0,1\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: value: .*value.*% 2ULL
// With unreach-call the caller can export parity for a variable-trip callee.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned value;
static void inner(unsigned n) {
  for (unsigned j = 0; j < n; j += __VERIFIER_nondet_uint() ? 1 : 2) {
    value += 2;
  }
}
int main(void) {
  unsigned outer = 0;
  while (__VERIFIER_nondet_uint() && outer < 5) {
    inner(outer);
    if (value % 2 != 0) reach_error();
    outer = (outer + __VERIFIER_nondet_uint()) % 5;
  }
}
