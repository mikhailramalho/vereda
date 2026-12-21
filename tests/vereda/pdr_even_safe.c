// RUN: --k-induction --max-k-step 128 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by PDR with rechecked inductive frame
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern unsigned __VERIFIER_nondet_uint(void);
extern _Bool __VERIFIER_nondet_bool(void);
extern void reach_error(void);
int main(void) {
  unsigned x = 2 * __VERIFIER_nondet_uint();
  while (__VERIFIER_nondet_bool()) {
    if (x == 101) reach_error();
    x = 3 * (x ^ 2);
  }
  return 0;
}
