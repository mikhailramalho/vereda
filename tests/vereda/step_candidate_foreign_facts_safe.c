// RUN: -m64 --k-induction --max-k-step 12 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 12 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// The twin of step_candidate_foreign_facts_false.c whose error needs x - i
// != n: the candidate, read under each arrival's own facts, still proves it.
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned x = n;
  unsigned i = 0;
  unsigned f = 0;
  while (__VERIFIER_nondet_uint()) {
    if (i == 5 && x != n + 5)
      reach_error();
    for (unsigned j = 0; j < 2; j++)
      ;
    x = x + 1;
    i = i + 1;
    f = 1;
  }
  if (f == 0)
    return 0;
  if (n != 5)
    abort();
  return 0;
}
