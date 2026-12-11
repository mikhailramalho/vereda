// RUN: -m32 --k-induction --max-k-step 2
// RUN: -m64 --k-induction --max-k-step 2
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Separate headers give both call sites their own inductive obligations.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static unsigned count(unsigned limit) {
  unsigned i = 0;
  while (i < limit)
    i += __VERIFIER_nondet_uint() & 1;
  unsigned j = 0;
  while (j < limit)
    j += __VERIFIER_nondet_uint() & 1;
  __VERIFIER_assert(i == limit && j == limit);
  return i;
}
int main(void) {
  unsigned a = count(200);
  unsigned b = count(400);
  __VERIFIER_assert(a == 200 && b == 400);
}
