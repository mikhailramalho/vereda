// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// A 64-bit index of 2^32 + 1, which clang truncates to the 32-bit pointer width, reads a[1] but is out of bounds (C17 6.5.6p8).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  long long i = __VERIFIER_nondet_uint() ? 0x100000001LL : 0;
  __VERIFIER_assert(a[i] == 5);
}
