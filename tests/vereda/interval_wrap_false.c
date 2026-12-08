// RUN: -m32 --k-induction --max-k-step 160
// RUN: -m64 --k-induction --max-k-step 160
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// x wraps from 127 to -128 after 128 iterations. An interval that assumed
// no wrap, [0,127], would prove the assertion.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  signed char x = 0;
  while (__VERIFIER_nondet_uint())
    x = (signed char)(x + 1);
  __VERIFIER_assert(x >= 0);
}
