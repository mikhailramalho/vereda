// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// A 64-bit integer of 2^32 + 1 added to a pointer truncates to 1 (C17 6.5.6p8).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  int *p = a;
  long long i = __VERIFIER_nondet_uint() ? 0x100000001LL : 0;
  __VERIFIER_assert(*(p + i) == 5);
}
