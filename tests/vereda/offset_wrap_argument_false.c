// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// The callee adds 2^63 bytes to a pointer already 2^63 bytes before a: the
// sum wraps back to a[0] (C17 6.5.6p8), and only the walker knows p's offset.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
static int get(int *p, long j) { return p[j]; }
int main(void) {
  int a[4] = {5, 5, 5, 5};
  int c = __VERIFIER_nondet_int();
  long i = c ? -(1L << 61) : 0, j = c ? -(1L << 61) : 0;
  __VERIFIER_assert(get(a + i, j) == 5);
}
