// RUN: -m32 --property unreach-call --k-induction --max-k-step 3 --witness -
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3 --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: entry_type: "violation_sequence"
// EXPECT: FAILED .*reach_error
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: invariant_set
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }

int main(void) {
  unsigned locked = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned request = __VERIFIER_nondet_uint();
    // Missing reset leaves the lock set after a previous request.
    if (request)
      locked = 1;
    if (!request && locked)
      reach_error();
  }
  return 0;
}
