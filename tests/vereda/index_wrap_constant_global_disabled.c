// RUN: -m64 --ub-pointer-check=false
// RUN: -m32 --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED.*array-bounds-violated
extern void __VERIFIER_assert(int);
int g[4] = {5, 5, 5, 5};
int main(void) {
  __VERIFIER_assert(g[(1UL << (sizeof(long) * 8 - 2)) + 1] == 5);
}
