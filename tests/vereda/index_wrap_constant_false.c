// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// A constant index wraps too (C17 6.5.6p8). On a global, clang folds the
// wrap away before Vereda sees it: index_wrap_constant_global_false.
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  __VERIFIER_assert(a[0x4000000000000001UL] == 5);
}
