// Both assertions can fail, on different runs. The one the solver's model
// violates is reported: naming the first would need a proof about it that
// the verdict does not depend on (#2662).
// EXPECT: FAILED +\[main\.assertion\.[12]\]
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (x > 10)
    __VERIFIER_assert(x < 100);
  __VERIFIER_assert(x != 5);
  return 0;
}
