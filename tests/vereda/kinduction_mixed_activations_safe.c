// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT-NOT: Inductive step unavailable
// EXPECT: Proved by k-induction
// Private volatile storage keeps the shared callee intact during call expansion.
// Its loop has two sequential activations and an activation inside a loop.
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
int main(void) {
  unsigned a = count(2);
  unsigned b = count(3);
  if (a != 2 || b != 3) reach_error();
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned c = count(x);
    if (c != x) reach_error();
    x = (x + 1) % 4;
  }
  return 0;
}
