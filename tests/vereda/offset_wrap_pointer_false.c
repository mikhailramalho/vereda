// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// p is 2^63 bytes before a, and p + j another 2^63: the sum wraps back to
// a[0] (C17 6.5.6p8). The offsets meet only through the variable p.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  int c = __VERIFIER_nondet_int();
  long i = c ? -(1L << 61) : 0, j = c ? -(1L << 61) : 0;
  int *p = a + i;
  __VERIFIER_assert(p[j] == 5);
}
