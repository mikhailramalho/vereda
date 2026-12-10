// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The store is at a choice of a + 1 and b: all four bytes reach the element
// written, not only the first (#1079).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0}, b[3] = {0, 0, 0};
  int *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0);
  p = p == a ? a + 1 : b;
  *p = 0x01010101;
  __VERIFIER_assert(a[1] == 0x01010101 || b[0] == 0x01010101);
}
