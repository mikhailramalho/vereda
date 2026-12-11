// Alternating the sign stays in range, but the loop has no finite bound.
// A successful negation cannot produce INT_MIN, so the next one is safe.
// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7 --witness -
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7 --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT: entry_type: "invariant_set"
// EXPECT: specification: .*G ! overflow
// EXPECT: content: \[\]
// EXPECT-NOT: type: loop_invariant
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int counter = 1;
  while (__VERIFIER_nondet_int())
    counter = -counter;
  return 0;
}
