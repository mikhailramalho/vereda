// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// a[i] is 2^63 bytes before a and a[i][j] 2^63 before that: each offset
// fits, their sum wraps back to a[0][0] (C17 6.5.6p8).
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4][4] = {{5, 5, 5, 5}, {5, 5, 5, 5}, {5, 5, 5, 5}, {5, 5, 5, 5}};
  int c = __VERIFIER_nondet_int();
  long i = c ? -(1L << 59) : 0, j = c ? -(1L << 61) : 0;
  __VERIFIER_assert(a[i][j] == 5);
}
