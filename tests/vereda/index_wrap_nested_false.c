// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// The row index times 16 wraps modulo 2^64 to offset 0 (C17 6.5.6p8).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4][4] = {{5, 5, 5, 5}, {5, 5, 5, 5}, {5, 5, 5, 5}, {5, 5, 5, 5}};
  unsigned long i = __VERIFIER_nondet_uint() ? 0x1000000000000000UL : 0;
  __VERIFIER_assert(a[i][1] == 5);
}
