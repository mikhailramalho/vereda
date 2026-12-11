// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 20
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 20
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Inductive step unavailable
// A helper with a loop, called twice from a loop body, is unrolled inside
// the step; it is not a sequential loop that must be entered once.
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
unsigned g(unsigned v) {
  for (int j = 0; j < 2; ++j)
    if (v > 5)
      v = 5;
  return v;
}
int main(void) {
  unsigned x = 0, y = 0;
  while (__VERIFIER_nondet_int())
    ++x;
  while (__VERIFIER_nondet_int()) {
    y = g(y) + 1;
    y = g(y);
  }
  if (y > 6) reach_error();
  return 0;
}
