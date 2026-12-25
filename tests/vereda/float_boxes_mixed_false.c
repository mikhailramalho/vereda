// RUN: -m32 --property unreach-call --incremental-bmc
// RUN: -m64 --property unreach-call --incremental-bmc
// EXPECT: Branching float boxes: reached
// EXPECT: ^VERIFICATION FAILED$
// Splitting the floats does not decide whether the two low bits agree.
// Independent float refinement can still propose opposite endpoints.
// The exact query confirms the proposal including the integer constraint.
extern void reach_error(void);
extern float __VERIFIER_nondet_float(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned word = __VERIFIER_nondet_uint();
  float x = __VERIFIER_nondet_float();
  float y = __VERIFIER_nondet_float();
  if (!(x >= 0 && x <= 1 && y >= 0 && y <= 1))
    return 0;
  float gap = x * (1 - x) + y * (1 - y);
  if (x != y && gap <= 0 && !((word ^ (word >> 1)) & 1))
    reach_error();
}
