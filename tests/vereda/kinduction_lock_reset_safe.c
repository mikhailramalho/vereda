// RUN: -m32 --property unreach-call --k-induction --max-k-step 3 --witness -
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3 --witness -
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: entry_type: "invariant_set"
// EXPECT-NOT: violation_sequence
// EXPECT-NOT: VERIFICATION FAILED
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }

int main(void) {
  unsigned locked = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned request = __VERIFIER_nondet_uint();
    locked = 0;
    if (request)
      locked = 1;
    if (!request && locked)
      reach_error();
  }
  return 0;
}
