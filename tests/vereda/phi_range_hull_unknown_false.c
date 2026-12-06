// RUN: --unwind 12
// RUN: -m32 --unwind 12
// EXPECT: ^VERIFICATION FAILED$
// An unbounded arrival prevents a hull, even though the other arrival has
// a useful interval. The unbounded arrival can violate the assertion.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

static int number(void) {
  if (__VERIFIER_nondet_int()) {
    int a = __VERIFIER_nondet_int();
    __VERIFIER_assume(a >= 128 && a <= 256);
    return a;
  }
  return __VERIFIER_nondet_int();
}

int main(void) {
  __VERIFIER_assert(number() >= 128);
}
