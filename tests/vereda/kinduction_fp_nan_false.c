// RUN: --property unreach-call --k-induction --max-k-step 3
// EXPECT: Retrying exact base FP checks
// EXPECT: ^VERIFICATION FAILED$
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  while (1) {
    float x = __VERIFIER_nondet_float();
    if (x == 0.0f) {
      volatile float quotient = x / x;
      if (quotient != quotient) reach_error();
    }
  }
}
