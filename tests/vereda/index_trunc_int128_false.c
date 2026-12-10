// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// A 128-bit index of 2^64 + 1 truncates to the 64-bit pointer width (C17 6.5.6p8).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  __int128 i = __VERIFIER_nondet_uint() ? ((__int128)1 << 64) + 1 : 0;
  __VERIFIER_assert(a[i] == 5);
}
