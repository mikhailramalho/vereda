// RUN: -m32 --property unreach-call --k-induction --max-k-step 3
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// The extra 1 means the residual is not just scaled.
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
    sum = sum * z + y + 1;
  }
}
