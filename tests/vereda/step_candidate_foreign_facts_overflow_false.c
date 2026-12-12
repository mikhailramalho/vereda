// RUN: -m64 --k-induction --max-k-step 12 --property-file %S/properties/no-overflow.prp
// RUN: -m32 --k-induction --max-k-step 12 --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// As step_candidate_foreign_facts_false.c for an overflow: x - i == n read
// under the facts after the loop (n == 5) hid the overflow at i == 5 for
// every other n.
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned x = n;
  unsigned i = 0;
  unsigned f = 0;
  int top = 2147483647;
  while (__VERIFIER_nondet_uint()) {
    if (i == 5)
      top = top + (x != 10);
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
