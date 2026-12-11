// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// An unsigned index of 2^64 - 1 steps back one element, where a negative index would be meant (C17 6.5.6p8).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  int *p = a + 2;
  unsigned long i = __VERIFIER_nondet_uint() ? -1UL : 0;
  __VERIFIER_assert(p[i] == 5);
}
