// RUN: --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Base FP abstraction proved safety checks
// EXPECT: Inductive step FP abstraction UNSAT
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  while (1) {
    float x = __VERIFIER_nondet_float(), y = __VERIFIER_nondet_float();
    if (x >= -10 && x <= 10 && y >= 1 && y <= 10) {
      volatile double product = (double)(x * y), quotient = (double)(x / y);
      if (product != product || quotient != quotient) reach_error();
    }
  }
}
