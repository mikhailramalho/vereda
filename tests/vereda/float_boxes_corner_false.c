// RUN: -m32 --property unreach-call --incremental-bmc
// RUN: -m64 --property unreach-call --incremental-bmc
// EXPECT: Branching float boxes: reached
// EXPECT: ^VERIFICATION FAILED$
// Only opposite endpoints satisfy the claim. The corner is a proposal,
// and the exact solver still has to confirm the violation.
extern void reach_error(void);
extern float __VERIFIER_nondet_float(void);
int main(void) {
  float x = __VERIFIER_nondet_float();
  if (!(x >= 0 && x <= 1))
    return 0;
  float y = __VERIFIER_nondet_float();
  if (!(y >= 0 && y <= 1))
    return 0;
  float gap = x * (1 - x) + y * (1 - y);
  if (x != y && gap <= 0)
    reach_error();
}
