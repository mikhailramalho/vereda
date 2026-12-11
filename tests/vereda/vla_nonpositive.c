// RUN: --unwind 1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: VLA array dimension must be greater than zero
// EXPECT: main.assertion.1
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int() % 8;
  int a[n];
  return sizeof(a) > 0 ? 0 : 1;
}
