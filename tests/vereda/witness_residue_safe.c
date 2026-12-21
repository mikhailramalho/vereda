// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT: type: loop_invariant
// EXPECT: value: .*value.*% 2ULL
// The first store breaks parity inside the callee. Only the caller
// header is a valid location for the even residue.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned value;
static void inner(void) {
  for (unsigned j = 0; j < 2; ++j)
    ++value;
}
int main(void) {
  unsigned outer = 0;
  while (outer < 300 && __VERIFIER_nondet_uint()) {
    inner();
    if (value % 2 != 0)
      reach_error();
    ++outer;
  }
}
unsigned value;
