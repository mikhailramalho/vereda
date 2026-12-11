// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// A constant index wraps too (C17 6.5.6p8).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int g[4] = {5, 5, 5, 5};
int main(void) {
  int a[4] = {5, 5, 5, 5};
  if (__VERIFIER_nondet_uint())
    __VERIFIER_assert(a[0x4000000000000001UL] == 5);
  else
    __VERIFIER_assert(g[0x4000000000000001UL] == 5);
}
