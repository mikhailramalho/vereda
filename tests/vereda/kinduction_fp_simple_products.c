// RUN: -m32 --property unreach-call --k-induction --max-k-step 3
// RUN: -m32 --property unreach-call --k-induction --max-k-step 3 --fp2bv
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Base FP abstraction
// EXPECT-NOT: Retrying exact base FP checks
// EXPECT-NOT: Inductive step FP abstraction
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  while (1) {
    float x = __VERIFIER_nondet_float();
    volatile float zero = x * -0.0f, unit = -1.0f * x;
    if (__builtin_isinf(x) && zero == zero)
      reach_error();
    if (x == 0.0f && (__builtin_signbit(x) == __builtin_signbit(zero) ||
                      __builtin_signbit(x) == __builtin_signbit(unit)))
      reach_error();
  }
}
