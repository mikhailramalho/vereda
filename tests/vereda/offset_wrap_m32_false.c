// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// At 32 bits, a[i] is 2^31 bytes before a and a[i][j] 2^31 before that:
// the sum wraps back to a[0][0] (C17 6.5.6p8).
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4][4] = {{5, 5, 5, 5}, {5, 5, 5, 5}, {5, 5, 5, 5}, {5, 5, 5, 5}};
  int c = __VERIFIER_nondet_int();
  int i = c ? -(1 << 27) : 0, j = c ? -(1 << 29) : 0;
  __VERIFIER_assert(a[i][j] == 5);
}
