// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// The index times 4 wraps modulo 2^32 to offset 4 (C17 6.5.6p8).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  unsigned i = __VERIFIER_nondet_uint() ? 0x40000001u : 0;
  __VERIFIER_assert(a[i] == 5);
}
