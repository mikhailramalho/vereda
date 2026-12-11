// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// The index times 12, no power of two, wraps modulo 2^64 to offset 8 (C17 6.5.6p8).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct S { int a, b, c; };
int main(void) {
  struct S s[4] = {{5, 5, 5}, {5, 5, 5}, {5, 5, 5}, {5, 5, 5}};
  unsigned long i = __VERIFIER_nondet_uint() ? 0x1555555555555556UL : 0; /* times 12: 2^64 + 8 */
  __VERIFIER_assert(s[i].b == 5);
}
