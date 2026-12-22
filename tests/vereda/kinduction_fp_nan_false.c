// RUN: --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Retrying exact base FP checks
// EXPECT: ^VERIFICATION FAILED$
extern float __VERIFIER_nondet_float(void);
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int main(void) {
  while (1) {
    float x = __VERIFIER_nondet_float();
    // A nonzero integer keeps the float-candidate probes, whose integer
    // inputs are zero, from finding the bug before the abstraction.
    if (__VERIFIER_nondet_int() && x == 0.0f) {
      volatile float quotient = x / x;
      if (quotient != quotient) reach_error();
    }
  }
}
