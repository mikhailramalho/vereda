// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// The index into a field array wraps modulo 2^64 to the field's first element (C17 6.5.6p8).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct S { int n; int f[4]; };
int main(void) {
  struct S s = {0, {5, 5, 5, 5}};
  unsigned long i = __VERIFIER_nondet_uint() ? 0x4000000000000000UL : 0;
  __VERIFIER_assert(s.f[i] == 5);
}
