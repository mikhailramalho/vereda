// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp --max-k-step 3
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Check the inner transition and its exit in original-width modular arithmetic.
// At the outer header value is even; j starts at zero. The inner invariant
// is (value - j) % 2 == 0, not parity of value at every inner visit.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
int main(void) {
  unsigned value = __VERIFIER_nondet_uint();
  unsigned j = __VERIFIER_nondet_uint();
  __VERIFIER_assume(j <= 2u && (value - j) % 2u == 0u);
  if (j < 2u) {
    value += 2u;
    ++j;
    if (j > 2u || (value - j) % 2u != 0u) reach_error();
  } else if (value % 2u != 0u) {
    reach_error();
  }
  return 0;
}
