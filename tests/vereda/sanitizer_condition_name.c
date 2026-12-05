// RUN: --ub-signed-overflow-check --multi-property
// RUN: --ub-signed-overflow-check
// EXPECT-NOT: FAILED +\[main\.assertion
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
_Bool __vereda_keep_sanitizer_condition(_Bool value) {
  return !value;
}
int main(void) {
  _Bool x = __VERIFIER_nondet_int() != 0;
  __VERIFIER_assert(__vereda_keep_sanitizer_condition(x) == !x);
  _BitInt(7) b = 62;
  ++b;
  __VERIFIER_assert(b == 63);
  return 0;
}
