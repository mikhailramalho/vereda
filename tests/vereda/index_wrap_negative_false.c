// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// A negative index times 4 wraps modulo 2^64 to offset 4 (C17 6.5.6p8).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  long i = __VERIFIER_nondet_uint() ? -0x4000000000000000L + 1 : 0;
  __VERIFIER_assert(a[i] == 5);
}
