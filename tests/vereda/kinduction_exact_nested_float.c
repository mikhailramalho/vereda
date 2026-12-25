// RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// EXPECT: Branching float boxes: refuted, [1-9][0-9]* boxes, 1 inputs
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The exact prefix has one input. Splitting its range at 0.5 shows
// that at least one of x and 1-x is at most 0.5 on every update.
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);
int main(void) {
  float x = __VERIFIER_nondet_float();
  if (!(x >= 0 && x <= 1))
    return 0;
  for (unsigned p = 0; p < 8; ++p)
    x = 1 - x;
  for (unsigned i = 0; i < 10; ++i)
    for (unsigned j = 0; j < 10; ++j)
      x = x * (1 - x);
  if (!(x <= 0.5f))
    reach_error();
}
