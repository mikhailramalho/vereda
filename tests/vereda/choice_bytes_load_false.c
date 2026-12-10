// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// As choice_bytes_load_safe, but the second byte of a[1] is not zero.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0x100}, b[3] = {0, 0, 0};
  int *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0);
  p = p == a ? a + 1 : b;
  __VERIFIER_assert(*p == 0);
}
