// RUN: -m32 --property unreach-call --k-induction --max-k-step 3
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each step multiplies the residual sum - x*y by a fresh input.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  unsigned sum = x * y;
  while (__VERIFIER_nondet_uint()) {
    if (sum != x * y)
      reach_error();
    unsigned z = __VERIFIER_nondet_uint();
    x = x * z + 1;
    sum = sum * z + y;
  }
}
