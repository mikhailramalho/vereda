// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT-NOT: Inductive step unavailable
// EXPECT: Proved by k-induction
// Private volatile storage keeps the shared callee intact during call expansion.
// Its loop has one outer activation and an activation inside a loop.
// The inner-only wrapper has no lexical loop. Its calls must not make
// the unique outer activation fail the entry audit.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned count(unsigned limit) {
  volatile unsigned local = 0;
  unsigned j = 0;
  while (j < limit) {
    j += __VERIFIER_nondet_uint() & 1;
  }
  if (j != limit || local != 0) reach_error();
  return j;
}
static unsigned invoke(unsigned limit) { return count(limit); }
int main(void) {
  unsigned a = count(2);
  if (a != 2) reach_error();
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned c = invoke(x);
    if (c != x) reach_error();
    x = (x + 1) % 4;
  }
  return 0;
}
