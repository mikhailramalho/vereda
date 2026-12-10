// RUN: -m64 --unwind 2 --no-unwinding-assertions
// RUN: -m64 --unwind 3 --no-unwinding-assertions
// EXPECT: ^VERIFICATION FAILED$
// As choice_bytes_cycle_safe, but a[1] differs in its second byte only, which
// the second iteration reads through a + 1.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0x100}, b[3] = {0, 0, 0};
  int *p = __VERIFIER_nondet_uint() ? a : b;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(*p == 0);
    p = p == a ? a + 1 : p == a + 1 ? a : b;
  }
}
