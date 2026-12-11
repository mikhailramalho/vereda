// RUN: --unwind 1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: VLA array dimension must be greater than zero
// EXPECT: main.assertion.1
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() % 8u;
  int a[n];
  return sizeof(a) > 0 ? 0 : 1;
}
