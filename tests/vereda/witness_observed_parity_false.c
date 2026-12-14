// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: loop_invariant
// One update breaks parity on the next visit.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned value;
static void advance(void) { value += 1; }
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    if (value % 2)
      reach_error();
    advance();
  }
}
