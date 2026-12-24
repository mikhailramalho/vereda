// RUN: --property unreach-call --k-induction --max-k-step 3
// EXPECT: Base FP abstraction proved safety checks
// EXPECT: Inductive step FP abstraction UNSAT
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

// x + y != x says that y is not zero, which ranges do not learn from it.
int main(void) {
  while (1) {
    float x = __VERIFIER_nondet_float(), y = __VERIFIER_nondet_float();
    if (x >= -10 && x <= 10 && y >= -10 && y <= 10 && x + y != x) {
      volatile double product = (double)(x * y), quotient = (double)(x / y);
      if (product != product || quotient != quotient) reach_error();
    }
  }
}
