// RUN: -m32 --k-induction --max-k-step 6 --multi-property --property-file %S/properties/unreach-call.prp --no-summarize-array-loops --witness -
// RUN: -m64 --k-induction --max-k-step 6 --multi-property --property-file %S/properties/unreach-call.prp --no-summarize-array-loops --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[loop\.assertion\.1\]
// EXPECT: limit = 2;
// EXPECT: function: "loop"
// EXPECT-NOT: no witness
// EXPECT: Properties: 1 checked, 0 passed, 1 failed, 0 not checked
// EXPECT-NOT: \[loop\.assertion\.2\]
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

// The first copy holds. Only the second copy can violate the source check.
void loop(unsigned limit) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 3);
  unsigned i = 0;
  while (i < n) {
    ++i;
    if (i > limit) reach_error();
  }
}
int main(void) {
  loop(3);
  loop(2);
  return 0;
}
