// RUN: --property unreach-call --k-induction --max-k-step 3
// EXPECT: Retrying exact base FP checks
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  while (1) {
    float x = __VERIFIER_nondet_float();
    if (x >= 1 && x <= 10 && !(x * 2.0f <= 20.0f))
      reach_error();
  }
}
