// RUN: --incremental-bmc
// EXPECT: Walk time: .*\(1 check,
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

#define ASSUME_NONZERO() __VERIFIER_assume(__VERIFIER_nondet_int() != 0)

int main(void) {
  unsigned x = (unsigned)__VERIFIER_nondet_int();

  if (x * x == 2) {
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    if (__VERIFIER_nondet_int())
      __VERIFIER_assert(0);
  }

  if (x * x == 4) {
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    ASSUME_NONZERO();
    if (__VERIFIER_nondet_int())
      __VERIFIER_assert(0);
  }
}
