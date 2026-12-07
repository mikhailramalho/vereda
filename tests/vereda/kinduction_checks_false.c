// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned x = 0, y = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x % 2 == 0);
    __VERIFIER_assert(y % 2 == 0);
    x += 2;
    y += 1;
  }
}
